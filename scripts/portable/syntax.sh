#!/usr/bin/env bash
# Checks C++ files with GCC and with Clang, without building anything, so that what one of them alone
# refuses is found in minutes. It reads the files from standard input, one path a line relative to
# the root of the tree. scripts/portable.cmd's syntax stage runs it in the image with the files a
# branch changes.
#
# Each file is parsed with -fsyntax-only under the flags CMakeLists.txt gives every source. The
# warnings a compiler finds only while it optimises are not reported. A header is compiled from a
# source that includes it alone, and what else includes it is not checked. Clang reads a header
# through the source of the same name instead, when that is checked too. The two compilers run side
# by side, V3D_JOBS processes of each. GCC is the image's own, and Clang the one that the image names
# in CC and CXX.
#
# The packages are the manifest's default features without OpenUSD, which takes longer to build than
# the rest together. They and GCC's flags come from configuring one small library, in a build
# directory of its own. Clang reads the headers of the same packages, which GCC built, since a
# syntax check links nothing. Its flags come from a second configure, which installs nothing.
#
# OpenUSD's headers, and those the build generates from the shaders, come from a Windows build of the
# tree, mounted at V3D_WINDOWS. OpenUSD's are the same on both platforms but for its libraries. They
# are copied beside the packages when the installed OpenUSD changes, since the mount is slow to read.
#
# A file this check cannot read is named at the end and does not fail it. It includes a header of
# Windows, of OSL or of a GPU's toolkit, or one the Windows build should hold and does not, or it is
# code for a GPU's compiler or for one instruction set. A missing header of the tree itself fails. An
# include whose case differs from its file's is not found on Windows, where the mounted tree ignores
# case.
set -euo pipefail

src="${V3D_SRC:-/src}"
work="${V3D_WORK:-/work}"
windows="${V3D_WINDOWS:-/windows}"
jobs="${V3D_JOBS:-$(getconf _NPROCESSORS_ONLN)}"
clang=("${CC:-clang}" "${CXX:-clang++}")
# Named for the C compiler, because a "+" in the path breaks some ports
build="$work/syntax-gcc"

mapfile -t files
if [ "${#files[@]}" = 0 ]; then
    echo "No C++ file is changed, so there is nothing to check"
    exit 0
fi

# GCC builds the packages, and vcpkg.sh names it to the triplet
export CC=gcc CXX=g++
# shellcheck source=vcpkg.sh
source "$(dirname "${BASH_SOURCE[0]}")/vcpkg.sh"

# The manifest without OpenUSD, in a directory of its own. The overlays are named by their paths in
# the tree, since vcpkg reads them relative to the manifest.
mkdir -p "$build/manifest"
jq 'walk(if type == "array" then map(select((type == "object" and .name == "usd") | not)) else . end)' "$src/vcpkg.json" > "$build/manifest/vcpkg.json"
jq --arg src "$src" '(."overlay-ports", ."overlay-triplets") |= map("\($src)/\(.)")' \
    "$src/vcpkg-configuration.json" > "$build/manifest/vcpkg-configuration.json"

# Configures the one library, for its flags
#
# @param 1 the build directory, and after it the options that this configure alone takes
configure() {
    cmake -S "$src" -B "$1" -G Ninja \
        -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_MANIFEST_DIR="$build/manifest" \
        -DVCPKG_INSTALLED_DIR="$build/vcpkg_installed" \
        -DV3D_BUILD_APPS=OFF \
        -DV3D_BUILD_TESTS=OFF \
        -DV3D_LIBRARIES=type \
        "${@:2}"
}

# vcpkg_options is set by vcpkg.sh
# shellcheck disable=SC2154
configure "$build" "${vcpkg_options[@]}"
CC="${clang[0]}" CXX="${clang[1]}" configure "$work/syntax-clang" -DVCPKG_MANIFEST_INSTALL=OFF

packages="$build/vcpkg_installed/x64-linux/include"
shared=(-fsyntax-only "-I$src" -isystem "$packages")
# What the packages' own targets add: the directories of those whose headers are included by name
# alone, and the definition that gives NanoVDB's tools OpenVDB's grids
for directory in Imath OpenEXR harfbuzz nanosvg thorvg-1; do
    shared+=(-isystem "$packages/$directory")
done
shared+=(-DNANOVDB_USE_OPENVDB)

# The paths a target hands its sources as text, such as a suite's fixtures. Only the build knows
# their values, so each is empty here.
while IFS= read -r name; do
    shared+=("-D$name=\"\"")
done < <(grep -rhoE --include=CMakeLists.txt 'V3D_[A-Z0-9_]+="' "$src/api" "$src/demos" "$src/imagetool" "$src/moya" "$src/vertical3d" | tr -d '="' | sort -u)

results=$(mktemp -d)
trap 'rm -rf "$results"' EXIT

# Writes a compiler's command: the compiler and the tree's flags, from the command of the library's
# first source, and the flags above. The source's own include directories, its output and its name
# are taken out.
#
# @param 1 the compiler's name
# @param 2 its build directory
write_flags() {
    local command flags=() skip=0 word
    read -ra command < <(jq -r '.[0].command' "$2/compile_commands.json")
    for word in "${command[@]}"; do
        if [ "$skip" = 1 ]; then
            skip=0
            continue
        fi
        case "$word" in
            -o | -c | -isystem) skip=1 ;;
            -I*) ;;
            *) flags+=("$word") ;;
        esac
    done
    printf '%s\0' "${flags[@]}" "${shared[@]}" > "$results/flags-$1"
}
write_flags GCC "$build"
write_flags Clang "$work/syntax-clang"

# Checks one file with one compiler. What the compiler wrote is kept in a log, and beside it a file
# named for how the check ended, unless the file passed.
#
# GCC takes several times as much memory as Clang for a file that includes OpenUSD's headers. The
# first stage does not give it those headers, and leaves each such file to the usd stage, which runs
# fewer processes. A compiler killed for want of memory is run again in the alone stage, one at a time.
#
# @param 1 the file's number
# @param 2 the compiler's name
# @param 3 the file
check() {
    local out="$results/$1-$2" directory="$3" flags header first status=0
    mapfile -d '' -t flags < "$results/flags-$2"
    # run names the stage in the environment
    # shellcheck disable=SC2154
    if [ "$2" = Clang ] || [ "$stage" != first ]; then
        # GCC warns of the old hash containers that OpenUSD's headers use, unless told they are meant
        flags+=(-isystem "$usd/include" -D_GLIBCXX_PERMIT_BACKWARD_HASH)
    fi
    # A target's generated headers are in the build directory of one of its sources' directories.
    # They are looked for last, since the mount is slow to search.
    while [[ "$directory" == */* ]]; do
        directory=${directory%/*}
        flags+=(-idirafter "$windows/$directory")
    done
    # the two sources that compile a third party's header, whose warnings the build turns off
    case "$3" in
        */CgltfImpl.cxx | */VmaImpl.cxx) flags+=(-w) ;;
    esac
    if [[ "$3" == *.h ]]; then
        echo "#include <$3>" > "$out.cxx"
        flags+=("$out.cxx")
    else
        flags+=("$src/$3")
    fi
    "${flags[@]}" > "$out.log" 2>&1 || status=$?
    if [ "$status" = 0 ]; then
        return
    fi
    # Clang is killed itself, and GCC reports that the program it started was
    if [ "$status" = 137 ] || grep -q 'Killed signal terminated program' "$out.log"; then
        if [ "$stage" != alone ]; then
            printf '%s\0' "$@" > "$out.killed"
            return
        fi
        echo "The compiler needs more memory than the container has. V3D_PORTABLE_MEMORY sets how much that is." >> "$out.log"
    fi
    if [ "$2" = GCC ] && [ "$stage" = first ] && [ -d "$usd" ] && grep -q "fatal error: pxr/" "$out.log"; then
        printf '%s\0' "$@" > "$out.usd"
        return
    fi
    # The first error decides, since those after it can follow from it. An #error in the tree says
    # that the file is compiled another way, and a GPU's qualifiers that a GPU's compiler reads it.
    # Clang gives an #error's text alone, and the line itself below it.
    first=$(grep -m 1 -A 1 -E '(^|[ :])error: ' "$out.log" || true)
    header=$(sed -nE "1s/.* fatal error: (.*): No such file or directory\$/\1/p; 1s/.* fatal error: '(.*)' file not found\$/\1/p" <<< "$first")
    case "$header" in
        '' | api/* | demos/* | imagetool/* | moya/* | vertical3d/*) ;;
        *) printf '%s\t%s: %s\n' "$2" "$3" "$header" > "$out.unchecked" && return ;;
    esac
    if [[ "$first" =~ \#error\ ([^$'\n']*) ]]; then
        printf '%s\t%s: %s\n' "$2" "$3" "${BASH_REMATCH[1]}" > "$out.unchecked"
    elif [[ "$first" == *"'__device__'"* || "$first" == *"'__global__'"* ]]; then
        printf '%s\t%s: %s\n' "$2" "$3" "a GPU's compiler" > "$out.unchecked"
    else
        echo "$3 ($2)" > "$out.failed"
    fi
}

# The results that ended one way, in the files' order
#
# @param 1 how they ended
ended() {
    find "$results" -name "*.$1" | sort -V
}

# Runs one stage over the checks on standard input
#
# @param 1 the stage
# @param 2 how many processes run at once
run() {
    stage="$1" xargs -0 -r -n 3 -P "$2" bash -c 'check "$@"' check
}

# Copies OpenUSD's headers from the Windows build, when they are not those copied last
copy_usd() {
    local installed="$windows/vcpkg_installed/x64-windows"
    local version="$installed/share/usd/vcpkg_abi_info.txt"
    if [ ! -d "$installed/include/pxr" ] || cmp -s "$version" "$usd/version"; then
        return
    fi
    echo "Copying OpenUSD's headers from the Windows build"
    rm -rf "$usd"
    mkdir -p "$usd/include"
    cp -r "$installed/include/pxr" "$usd/include/"
    cp "$version" "$usd/version"
}

usd="$build/openusd"
export -f check
export src results usd windows

copy_usd
declare -A listed
for file in "${files[@]}"; do
    listed[$file]=1
done
for index in "${!files[@]}"; do
    file="${files[$index]}"
    printf '%s\0' "$index" GCC "$file"
    if [[ "$file" != *.h || (-z "${listed[${file%.h}.cxx]:-}" && -z "${listed[${file%.h}.cpp]:-}") ]]; then
        printf '%s\0' "$index" Clang "$file"
    fi
done | run first $((jobs * 2))

if [ -n "$(ended usd)" ]; then
    # GCC takes up to 2.5 GB for each
    memory=$(cat /sys/fs/cgroup/memory.max 2> /dev/null || echo max)
    if [ "$memory" = max ]; then
        memory=$(awk '/^MemTotal/ { printf "%.0f", $2 * 1024 }' /proc/meminfo)
    fi
    most=$((memory / 2500000000))
    most=$((most > jobs * 2 ? jobs * 2 : most))
    ended usd | xargs cat | run usd $((most > 0 ? most : 1))
fi
ended killed | xargs -r cat | run alone 1

ended failed | while IFS= read -r failed; do
    echo
    echo "==================== $(cat "$failed")"
    cat "${failed%.failed}.log"
done
echo
unchecked=$(ended unchecked | xargs -r cat)
if [ -n "$unchecked" ]; then
    echo "Not checked, each for what it needs and this check does not have:"
    # a file that neither compiler could check, for one reason, is named once
    awk -F '\t' '
        { if (!($2 in by)) order[++count] = $2; else both[$2] = 1; by[$2] = $1 }
        END { for (i = 1; i <= count; i++) print "  " order[i] (order[i] in both ? "" : " (" by[order[i]] ")") }' <<< "$unchecked"
    if grep -qE ': (pxr/.*|.*\.inc)$' <<< "$unchecked"; then
        echo "OpenUSD's headers and the generated ones, pxr/ and .inc, are read from a Windows build of this tree."
        if [ -d "$windows" ]; then
            echo "The one read here lacks those named above. Build it, or name another in V3D_PORTABLE_BUILD."
        else
            printf '%s\n' 'There is none in out\build\x64-Debug. Build that one, or name another in V3D_PORTABLE_BUILD.'
        fi
    fi
fi

# How many files ended one way with either compiler
#
# @param 1 how they ended
count() {
    ended "$1" | sed 's/-[^-]*$//' | uniq | wc -l
}
failures=$(count failed)
echo "${#files[@]} files, $failures failed, $(count unchecked) not checked"
[ "$failures" = 0 ]
