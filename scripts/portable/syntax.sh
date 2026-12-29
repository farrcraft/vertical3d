#!/usr/bin/env bash
# Checks C++ files with the compiler CC and CXX name, without building anything, so that what GCC
# alone refuses is found in minutes. It reads the files from standard input, one path a line
# relative to the root of the tree. scripts/portable.cmd's syntax stage runs it in the image with the
# files a branch changes.
#
# Each file is parsed with -fsyntax-only under the flags CMakeLists.txt gives every source. The
# warnings a compiler finds only while it optimises are not reported. A header is compiled from a
# source that includes it alone, and what else includes it is not checked.
#
# The packages are the manifest's default features without OpenUSD, which takes longer to build than
# the rest together. They and the flags come from configuring one small library, in a build
# directory of its own.
#
# A file this check cannot read is named at the end and does not fail it. It includes a header of
# OpenUSD, of Windows or of a GPU's toolkit, or one the build generates, or it is code for a GPU's
# compiler or for one instruction set. A missing header of the tree itself fails. An include whose
# case differs from its file's is not found on Windows, where the mounted tree ignores case.
set -euo pipefail

src="${V3D_SRC:-/src}"
work="${V3D_WORK:-/work}"
jobs="${V3D_JOBS:-$(getconf _NPROCESSORS_ONLN)}"
# Named for the C compiler, because a "+" in the path breaks some ports
build="$work/syntax-$(basename "${CC:-cc}")"

mapfile -t files
if [ "${#files[@]}" = 0 ]; then
    echo "No C++ file is changed, so there is nothing to check"
    exit 0
fi

# shellcheck source=vcpkg.sh
source "$(dirname "${BASH_SOURCE[0]}")/vcpkg.sh"

# The manifest without OpenUSD, in a directory of its own. The overlays are named by their paths in
# the tree, since vcpkg reads them relative to the manifest.
mkdir -p "$build/manifest"
jq 'walk(if type == "array" then map(select((type == "object" and .name == "usd") | not)) else . end)' "$src/vcpkg.json" > "$build/manifest/vcpkg.json"
jq --arg src "$src" '(."overlay-ports", ."overlay-triplets") |= map("\($src)/\(.)")' \
    "$src/vcpkg-configuration.json" > "$build/manifest/vcpkg-configuration.json"

# vcpkg_options is set by vcpkg.sh
# shellcheck disable=SC2154
cmake -S "$src" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_MANIFEST_DIR="$build/manifest" \
    -DV3D_BUILD_APPS=OFF \
    -DV3D_BUILD_TESTS=OFF \
    -DV3D_LIBRARIES=type \
    "${vcpkg_options[@]}"

# The compiler and the tree's flags, from the command of the library's first source. Its own include
# directories, its output and its name are taken out.
read -ra command < <(jq -r '.[0].command' "$build/compile_commands.json")
flags=()
skip=0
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
packages="$build/vcpkg_installed/x64-linux/include"
flags+=(-fsyntax-only "-I$src" -isystem "$packages")
# What the packages' own targets add: the directories of those whose headers are included by name
# alone, and the definition that gives NanoVDB's tools OpenVDB's grids
for directory in Imath OpenEXR harfbuzz nanosvg thorvg-1; do
    flags+=(-isystem "$packages/$directory")
done
flags+=(-DNANOVDB_USE_OPENVDB)

# The paths a target hands its sources as text, such as a suite's fixtures. Only the build knows
# their values, so each is empty here.
while IFS= read -r name; do
    flags+=("-D$name=\"\"")
done < <(grep -rhoE --include=CMakeLists.txt 'V3D_[A-Z0-9_]+="' "$src/api" "$src/demos" "$src/imagetool" "$src/moya" "$src/vertical3d" | tr -d '="' | sort -u)

results="$build/results"
rm -rf "$results"
mkdir -p "$results"
printf '%s\0' "${flags[@]}" > "$build/flags"

# Checks one file. What the compiler wrote is kept in a file named for how it ended.
#
# @param 1 the file's number, which names its result
# @param 2 the file
check() {
    local out="$results/$1" flags header first
    mapfile -d '' -t flags < "$build/flags"
    local compile=("${flags[@]}" "$src/$2")
    if [[ "$2" == *.h ]]; then
        echo "#include <$2>" > "$out.cxx"
        compile=("${flags[@]}" "$out.cxx")
    fi
    # the two sources that compile a third party's header, whose warnings the build turns off
    case "$2" in
        */CgltfImpl.cxx | */VmaImpl.cxx) compile+=(-w) ;;
    esac
    if "${compile[@]}" > "$out.log" 2>&1; then
        return
    fi
    # The first error decides, since those after it can follow from it. An #error in the tree says
    # that the file is compiled another way, and a GPU's qualifiers that a GPU's compiler reads it.
    first=$(grep -m 1 -E '(^|[ :])error: ' "$out.log" || true)
    case "$first" in
        *" fatal error: "*": No such file or directory")
            header=${first#*fatal error: }
            header=${header%: No such file or directory}
            case "$header" in
                api/* | demos/* | imagetool/* | moya/* | vertical3d/*) ;;
                *) echo "$2: $header" > "$out.unchecked" && return ;;
            esac
            ;;
        *" error: #error "*) echo "$2: ${first#*#error }" > "$out.unchecked" && return ;;
        *"'__device__'"* | *"'__global__'"*) echo "$2: a GPU's compiler" > "$out.unchecked" && return ;;
    esac
    echo "$2" > "$out.failed"
}
export -f check
export src build results

for index in "${!files[@]}"; do
    printf '%s\0%s\0' "$index" "${files[$index]}"
done | xargs -0 -n 2 -P "$jobs" bash -c 'check "$1" "$2"' check

for failed in $(find "$results" -name '*.failed' | sort -V); do
    echo
    echo "==================== $(cat "$failed")"
    cat "${failed%.failed}.log"
done
echo
unchecked=$(find "$results" -name '*.unchecked' | wc -l)
if [ "$unchecked" != 0 ]; then
    echo "Not checked, each for what it needs and this check does not have:"
    find "$results" -name '*.unchecked' | sort -V | xargs cat | sed 's/^/  /'
fi
failures=$(find "$results" -name '*.failed' | wc -l)
echo "${#files[@]} files, $failures failed, $unchecked not checked"
[ "$failures" = 0 ]
