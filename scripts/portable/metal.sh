#!/usr/bin/env bash
# Tries moya's kernel on an Apple GPU. It asks what Metal's compiler takes of the kernel's C++, runs
# one stage of it on the GPU against the CPU's values, and traces through Metal's own structures.
#
#   scripts/portable/metal.sh
#
# Run it on a Mac, from anywhere, with nothing after its name. It builds nothing of the tree but the
# sources in scripts/portable/metal, opens no window, and installs nothing. Where a tool is missing
# it says what to install, and goes on with what it can. A part that fails does not stop the next.
#
# It prints findings short enough to paste. out/mac/metal holds them in findings.txt, beside every
# text it compiled and each compiler's full output. The run before is kept in out/mac/metal-previous.

set -uo pipefail

if [ "$(uname -s)" != Darwin ]; then
    echo "metal.sh runs on macOS alone. It needs Metal and an Apple GPU."
    exit 1
fi

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TRIAL="$ROOT/scripts/portable/metal"
WORK="$ROOT/out/mac/metal"
BIN="$WORK/bin"
rm -rf "$WORK-previous"
[ ! -d "$WORK" ] || mv "$WORK" "$WORK-previous"
mkdir -p "$BIN"

# Runs a command, and stops it after a number of seconds. macOS has no timeout of its own.
limited() {
    perl -e 'my $limit = shift; my $child = fork; if (!$child) { setpgrp(0, 0); exec @ARGV or exit 127; }
        $SIG{ALRM} = sub { kill "KILL", -$child; print STDERR "stopped after $limit seconds\n"; exit 124; };
        alarm $limit; waitpid($child, 0); exit(($? & 127) ? 128 + ($? & 127) : $? >> 8);' "$@"
}

# shellcheck source=scripts/portable/metal/prepare.sh
. "$TRIAL/prepare.sh"

part() {
    printf '\n== %s\n' "$1"
}

# Builds one of the trial's programs from its sources. A failure prints the first errors.
build() {
    local name="$1"
    shift
    if "$HOSTCXX" -std=c++20 -O2 -ffp-contract=off -fobjc-arc -Wno-deprecated-declarations -I"$ROOT" -isystem "$INCLUDES" "$@" \
        -framework Foundation -framework Metal -framework CoreGraphics -o "$BIN/$name" > "$WORK/build-$name.log" 2>&1; then
        return 0
    fi
    echo "the program $name does not build:"
    grep 'error' "$WORK/build-$name.log" | head -n 5 | cut -c 1-200
    return 1
}

# Runs one of the programs that build made, with a label before each line it prints.
show() {
    local label="$1" name="$2" code=0
    shift 2
    [ -x "$BIN/$name" ] || { echo "$label: not run, since its program did not build"; return 1; }
    limited 180 "$BIN/$name" "$@" > "$WORK/run.log" 2>&1 || code=$?
    { echo "--- $label"; cat "$WORK/run.log"; } >> "$WORK/runs.log"
    head -n 8 "$WORK/run.log" | cut -c 1-300 | sed "s|^|$label: |"
    [ "$code" -eq 0 ] || echo "$label: failed with $code"
    return "$code"
}

# Runs a program over a library as show does, where the device takes the library's language. Where it
# does not, the library compiled ahead of time and would not load.
show_in() {
    local language="$1"
    shift
    case " $DEVICE " in
        *" $language "*) show "$@" ;;
        *) echo "$1: compiles, and is not run, since the device does not take $language" ;;
    esac
}

# Finds glm and NanoVDB in a vcpkg install of this tree, in Homebrew's, or fetches the versions the
# tree uses. INCLUDES becomes a directory of links to the two.
find_headers() {
    local name candidate found
    INCLUDES="$WORK/include"
    mkdir -p "$INCLUDES"
    for name in glm nanovdb; do
        found=""
        for candidate in "$ROOT"/out/mac/*/vcpkg_installed/*/include "$ROOT"/out/build/*/vcpkg_installed/*/include "$ROOT"/vcpkg_installed/*/include \
            /opt/homebrew/include /usr/local/include; do
            [ -d "$candidate/$name" ] && { found="$candidate/$name"; break; }
        done
        if [ -z "$found" ] && [ "$name" = glm ]; then
            limited 300 git clone --quiet --depth 1 --branch 1.0.3 https://github.com/g-truc/glm.git "$WORK/fetched/glm" > "$WORK/fetch-glm.log" 2>&1 &&
                found="$WORK/fetched/glm/glm"
        elif [ -z "$found" ]; then
            limited 300 git clone --quiet --depth 1 --branch v12.0.1 --filter=blob:none --sparse https://github.com/AcademySoftwareFoundation/openvdb.git \
                "$WORK/fetched/openvdb" > "$WORK/fetch-nanovdb.log" 2>&1 &&
                limited 300 git -C "$WORK/fetched/openvdb" sparse-checkout set nanovdb >> "$WORK/fetch-nanovdb.log" 2>&1 &&
                found="$WORK/fetched/openvdb/nanovdb/nanovdb"
        fi
        if [ -n "$found" ] && [ -d "$found" ]; then
            ln -s "$found" "$INCLUDES/$name"
            echo "$name: $found"
        else
            echo "$name: not found, and not fetched. See $WORK/fetch-$name.log"
        fi
    done
}

# Prints the compiler, and sets OFFLINE where the command-line one works, DEVICE to the versions
# the device's own takes, and LANGUAGES to what either takes, the newest first. NEWEST holds two of
# them, for the parts that take long.
part_compiler() {
    local version language taken="" refused="" ahead="" reasons=""
    part "the compiler"
    echo "macOS $(sw_vers -productVersion), $(sysctl -n machdep.cpu.brand_string), $("$HOSTCXX" --version | head -n 1)"
    echo "SDK $(xcrun --show-sdk-version 2>/dev/null || echo unknown), developer directory $(xcode-select -p 2>/dev/null || echo none)"
    # the tool can be a stub that is there with no compiler behind it, so its version is what counts
    if version="$(limited 60 xcrun metal --version 2>&1)"; then
        OFFLINE=yes
        echo "metal: $(printf '%s\n' "$version" | head -n 1)"
    else
        echo "metal: no command-line compiler. With Xcode 26 or later: xcodebuild -downloadComponent MetalToolchain"
        echo "metal: with the Command Line Tools alone, install Xcode first. It is asked only for versions that the device's own compiler refuses."
    fi
    build compile "$TRIAL/host/Compile.mm" "$TRIAL/host/Device.mm"
    build describe "$TRIAL/host/Describe.mm" "$TRIAL/host/Device.mm"
    show device describe
    printf '#include <metal_stdlib>\nkernel void nothing() {}\n' > "$WORK/nothing.metal"
    for language in 4.1 4.0 3.2 3.1; do
        if compile_here "$WORK/nothing.metal" "$language" precise; then
            DEVICE="$DEVICE $language"
            taken="$taken $language"
            continue
        fi
        refused="$refused $language"
        reasons="$reasons    $language: $(grep -m 1 . "$WORK/nothing.metal.$language.log" | cut -c 1-250)
"
        if [ -n "$OFFLINE" ] && compile_ahead "$WORK/nothing.metal" "$language" precise; then
            ahead="$ahead $language"
            taken="$taken $language"
        fi
    done
    LANGUAGES="$taken"
    NEWEST="$(echo "$taken" | awk '{ print $1, $2 }')"
    echo "language versions the device's compiler takes:${DEVICE:- none}; refuses:${refused:- none}"
    printf '%s' "$reasons"
    [ -z "$OFFLINE" ] || echo "of those it refuses, the command-line compiler takes:${ahead:- none}"
}

# Asks each question of the language in every version. The first error follows a refusal.
part_language() {
    local file question language line first
    part "what the language takes"
    mkdir -p "$WORK/language"
    awk -v dir="$WORK/language" '/^\/\/ ask / { n++; file = sprintf("%s/%02d.metal", dir, n);
        print "#include <metal_stdlib>\nusing namespace metal;" > file; print > file; next } file != "" { print > file }' "$TRIAL/language/Questions.metal"
    for file in "$WORK"/language/*.metal; do
        question="$(sed -n 's|^// ask ||p' "$file")"
        line=""
        first=""
        for language in $LANGUAGES; do
            if compile "$file" "$language" precise; then
                line="$line $language yes"
            else
                line="$line $language NO"
                [ -n "$first" ] || first="$(grep -m 1 'error: ' "$file.$language.log" | sed 's/^.*error: //' | cut -c 1-200)"
            fi
        done
        echo "$question:$line"
        [ -z "$first" ] || echo "    $first"
    done
}

# Finds which functions of <cmath> that the kernel names are missing from Metal's library.
part_maths() {
    local name language missing
    part "the maths library"
    {
        printf '#include <metal_stdlib>\n'
        for name in abs acos acosh asin asinh atan atanh ceil cos cosh erf exp exp2 expm1 fabs floor isfinite isinf isnan log log10 log1p log2 rint round \
            signbit sin sinh sqrt tan tanh trunc cbrt; do
            printf 'float use_%s(float x) { return float(metal::%s(x)); }\n' "$name" "$name"
        done
        for name in atan2 copysign fmax fmin fmod hypot nextafter pow; do
            printf 'float use_%s(float x, float y) { return metal::%s(x, y); }\n' "$name" "$name"
        done
        printf 'float use_fma(float x, float y, float z) { return metal::fma(x, y, z); }\n'
    } > "$WORK/maths.metal"
    for language in $LANGUAGES; do
        compile "$WORK/maths.metal" "$language" precise
        missing="$(grep 'error: ' "$WORK/maths.metal.$language.log" | sed -n "s/^.*no member named '\([a-z0-9]*\)'.*/\1/p" | sort -u | tr '\n' ' ')"
        echo "$language: missing: ${missing:-none}, $(count_errors "$WORK/maths.metal.$language.log") errors"
    done
}

# Compiles each header of glm that the kernel includes, as it is and rewritten. The errors printed
# are the last rung's, since each rung mends what the one below it reports.
part_glm() {
    local header name rung language total=0 line good log
    part "glm"
    [ -d "$INCLUDES/glm" ] || { echo "not run, since glm was not found"; return; }
    mkdir -p "$WORK/glm"
    grep -rhoE '#include <glm/[a-z0-9_/]+\.hpp>' "$ROOT/moya/libmoya/kernel" | sed -e 's/^.*<//' -e 's/>$//' | sort -u > "$WORK/glm/headers"
    while IFS= read -r header; do
        name="$(echo "$header" | tr '/.' '__')"
        printf '#include <%s>\n' "$header" > "$WORK/glm/$name.h"
        gather "$WORK/glm/$name.h" "$WORK/glm/$name.gathered" || { echo "$header: not gathered, see $WORK/glm/$name.gathered.log"; continue; }
        total=$((total + 1))
    done < "$WORK/glm/headers"
    for language in $NEWEST; do
        line=""
        for rung in 0 1 2 3 4 5; do
            good=0
            log="$WORK/glm/errors.$language.$rung.log"
            : > "$log"
            for name in "$WORK"/glm/*.gathered; do
                rewrite "$rung" "$name" "$name.$rung.metal"
                if compile "$name.$rung.metal" "$language" precise; then
                    good=$((good + 1))
                else
                    cat "$name.$rung.metal.$language.log" >> "$log"
                fi
            done
            line="$line; $(rung_name "$rung") $good, $(count_errors "$log") errors"
            [ "$good" -lt "$total" ] || break
        done
        echo "$language: of $total headers, compiled ${line#; }"
        [ "$good" -eq "$total" ] || kinds_of_error "$log" 6
    done
}

# Climbs the ladder with one gathered text until it compiles, and prints the errors of each rung.
# TEXT names the text that compiled, and RUNG its rung.
climb() {
    local gathered="$1" language="$2" rung line="" text
    for rung in 0 1 2 3 4 5; do
        text="$gathered.$language.$rung.metal"
        rewrite "$rung" "$gathered" "$text"
        if compile "$text" "$language" precise; then
            echo "$language: ${line}$(rung_name "$rung") compiles. Changed: $(cat "$text.changes")"
            TEXT="$text"
            RUNG="$rung"
            return 0
        fi
        line="$line$(rung_name "$rung") $(count_errors "$text.$language.log") errors; "
    done
    echo "$language: ${line}none compiles. The last rung's errors:"
    kinds_of_error "$text.$language.log" 6
    return 1
}

# Runs a text again whose plain pointers compiled: with the pointer in kernel::Array marked device,
# and with every pointer marked. What a plain pointer costs shows beside the run before.
try_marks() {
    local gathered="$1" language="$2" program="$3" rung label text
    [ "$RUNG" -lt 5 ] || return 0
    for rung in "$RUNG" 5; do
        label="$language precise, Array's pointer marked device"
        [ "$rung" -lt 5 ] || label="$language precise, every pointer marked"
        text="$gathered.$language.$rung.marked.metal"
        rewrite "$rung" "$gathered" "$text" device
        if compile "$text" "$language" precise; then
            show_in "$language" "$label" "$program" "$LIBRARY" "$language" precise
        else
            echo "$label: $(count_errors "$text.$language.log") errors:"
            kinds_of_error "$text.$language.log" 3
        fi
    done
}

# Runs the conductor's evaluation on the GPU, from the kernel's own source.
part_shade() {
    local language
    part "a real stage: the conductor's evaluation, with Metal's language made from the kernel's source"
    build shade "$TRIAL/shade/Shade.mm" "$TRIAL/shade/Cases.cxx" "$TRIAL/host/Device.mm" "$TRIAL/host/Difference.cxx"
    gather "$TRIAL/shade/Shade.metal" "$WORK/shade" || { echo "not gathered:"; grep -m 3 'error' "$WORK/shade.log"; return; }
    for language in $LANGUAGES; do
        climb "$WORK/shade" "$language" || continue
        # the climb leaves the precise library in LIBRARY
        show_in "$language" "$language precise" shade "$LIBRARY" "$language" precise
        compile "$TEXT" "$language" fast && show_in "$language" "$language fast" shade "$LIBRARY" "$language" fast
        try_marks "$WORK/shade" "$language" shade
        # a library made ahead of time is what a release would carry
        case "${OFFLINE:+ $DEVICE }" in *" $language "*) ;; *) continue ;; esac
        compile_ahead "$TEXT" "$language" precise && show "$language precise, compiled ahead" shade "$LIBRARY" "$language" precise
    done
}

# Measures what a pointer costs whose address space the compiler cannot see, because a buffer holds
# it. The conductor's evaluation reads a little through such pointers, and the chain does nothing else.
part_held() {
    local name source language
    part "pointers that a buffer holds"
    build reach "$TRIAL/reach/Reach.mm" "$TRIAL/host/Device.mm" "$TRIAL/host/Difference.cxx"
    for name in shade reach; do
        source="$TRIAL/shade/Held.metal"
        [ "$name" = shade ] || source="$TRIAL/reach/Reach.metal"
        echo "$name:"
        gather "$source" "$WORK/held-$name" || { echo "not gathered:"; grep -m 3 'error' "$WORK/held-$name.log"; continue; }
        for language in $NEWEST; do
            climb "$WORK/held-$name" "$language" || continue
            show_in "$language" "$language precise" "$name" "$LIBRARY" "$language" precise
            try_marks "$WORK/held-$name" "$language" "$name"
        done
    done
}

# Counts what is wrong with the whole kernel as Metal, by who owns the line and by kind. The last
# rung's errors in glm, in NanoVDB and in anything else are printed too.
part_whole() {
    local language rung last text log all moya glm nanovdb
    part "the whole kernel"
    gather "$ROOT/moya/libmoya/kernel/Kernel.cxx" "$WORK/whole" || { echo "not gathered:"; grep -m 3 'error' "$WORK/whole.log"; return; }
    for language in $NEWEST; do
        # the last rung is for the languages that have no pointer without an address space
        last=5
        [ "$language" != 4.1 ] || last=4
        for rung in 0 4 5; do
            [ "$rung" -le "$last" ] || continue
            text="$WORK/whole.$language.$rung.metal"
            rewrite "$rung" "$WORK/whole" "$text"
            if compile "$text" "$language" precise; then
                echo "$language $(rung_name "$rung"): compiles"
                break
            fi
            log="$text.$language.log"
            all="$(count_errors "$log")"
            moya="$(grep 'error: ' "$log" | grep -c '/moya/')"
            glm="$(grep 'error: ' "$log" | grep -c '/glm/')"
            nanovdb="$(grep 'error: ' "$log" | grep -c '/nanovdb/')"
            echo "$language $(rung_name "$rung"): $all errors, $moya in moya, $glm in glm, $nanovdb in NanoVDB, $((all - moya - glm - nanovdb)) elsewhere"
            kinds_of_error "$log" 16 /moya/
            [ "$rung" -eq "$last" ] || continue
            kinds_of_error "$log" 8 /glm/
            kinds_of_error "$log" 16 /nanovdb/
            kinds_of_error "$log" 4 '^(?!.*/(moya|glm|nanovdb)/)'
        done
    done
}

# Takes the same evaluation through Clang and SPIR-V to Metal's language. Precise maths still lets
# Metal contract a product and a sum, and the text says nothing of it, so the text also runs with
# the pragma that the kernel's own source has.
part_translated() {
    local tools="" name missing="" language number text maths
    part "a translated kernel: the same evaluation through Clang and SPIR-V"
    for name in /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin; do
        [ -x "$name/llc" ] && { tools="$name"; break; }
    done
    [ -n "$tools" ] || missing="llvm"
    command -v spirv-cross > /dev/null || missing="$missing spirv-cross"
    command -v spirv-val > /dev/null || missing="$missing spirv-tools"
    if [ -n "$missing" ]; then
        echo "not run. Install with Homebrew, then run this script again: brew install $missing"
        return
    fi
    echo "$("$tools/clang++" --version | head -n 1), $(spirv-cross --revision 2>&1 | head -n 1)"
    if ! (
        set -e
        cd "$WORK"
        unset SDKROOT
        "$tools/clang++" -std=c++20 -O2 --target=spirv1.6-unknown-vulkan1.3-compute -nostdinc -ffp-contract=off -fno-math-errno -fno-vectorize \
            -fno-slp-vectorize -mllvm -inline-threshold=1000000 -mllvm -unroll-threshold=100000 -w -I"$TRIAL/std" -I"$ROOT" -isystem "$INCLUDES" -S -emit-llvm \
            "$TRIAL/shade/Translated.cxx" -o translated.ll
        "$tools/llvm-link" -S translated.ll "$TRIAL/shade/Translated.ll" -o linked.ll
        "$tools/opt" -S -passes='internalize,always-inline,sroa,globaldce' -internalize-public-api-list=shade linked.ll -o entry.ll
        "$tools/llc" -O2 -mtriple=spirv1.6-unknown-vulkan1.3-compute -filetype=obj entry.ll -o translated.spv
        spirv-val --target-env vulkan1.3 translated.spv
    ) > "$WORK/translated.log" 2>&1; then
        echo "SPIR-V fails:"
        grep -v '^warning' "$WORK/translated.log" | head -n 6 | cut -c 1-200
        return
    fi
    for language in $LANGUAGES; do
        number="$(echo "$language" | awk -F. '{ printf "%d%02d00", $1, $2 }')"
        text="$WORK/translated.$language.metal"
        if ! spirv-cross "$WORK/translated.spv" --msl --msl-version "$number" --msl-decoration-binding --output "$text" > "$text.log" 2>&1; then
            echo "$language: spirv-cross fails: $(head -n 1 "$text.log")"
            continue
        fi
        if ! compile "$text" "$language" precise; then
            echo "$language: $(count_errors "$text.$language.log") errors:"
            kinds_of_error "$text.$language.log" 4
            continue
        fi
        show_in "$language" "$language precise, contraction allowed" shade "$LIBRARY" "$language" precise
        { printf '#include <metal_stdlib>\n#pragma METAL fp contract(off)\n'; cat "$text"; } > "$text.off.metal"
        for maths in precise fast; do
            compile "$text.off.metal" "$language" "$maths" && show_in "$language" "$language $maths" shade "$LIBRARY" "$language" "$maths"
        done
    done
}

# Compares the edge function in pairs of floats with the CPU's double.
part_edges() {
    local language
    part "the edges: the triangle's edge function in pairs of floats"
    build edge "$TRIAL/edge/Edge.mm" "$TRIAL/edge/Crossings.cxx" "$TRIAL/host/Device.mm"
    gather "$TRIAL/edge/Edge.metal" "$WORK/edge" || { echo "not gathered:"; grep -m 3 'error' "$WORK/edge.log"; return; }
    # a library for a version that the device refuses may not load on this macOS
    for language in ${DEVICE:-$LANGUAGES}; do
        climb "$WORK/edge" "$language" || continue
        show "precise" edge "$LIBRARY" "$language" precise
        compile "$TEXT" "$language" fast && show "fast" edge "$LIBRARY" "$language" fast
        # the values do not depend on the version, so one is enough
        return
    done
}

# Traces each case through Metal's structures, and checks some of the rays on the CPU. The newest
# language is tried as well as the oldest that compiles the case.
part_trace() {
    local row number scene label text language tried="" newest="${NEWEST%% *}"
    part "a trace, each case in the oldest language that compiles it and in the newest"
    build trace "$TRIAL/trace/Trace.mm" "$TRIAL/trace/Structures.mm" "$TRIAL/trace/Scene.cxx" "$TRIAL/host/Device.mm"
    for row in "1:mesh:a mesh" "2:boxes:boxes, by an intersection function" "3:boxes:boxes, by a query" "4:cut:a cut-out, by an intersection function" \
        "5:cut:a cut-out, by a query" "6:nested:nested instances" "7:nested:nested instances, by a query" "8:instance-motion:moving instances" \
        "9:vertex-motion:moving vertices" "10:nested-motion:moving instances inside instances"; do
        number="${row%%:*}"
        label="${row#*:}"
        scene="${label%%:*}"
        label="${label#*:}"
        text="$WORK/trace-$number.metal"
        {
            echo "#define TRIAL_CASE $number"
            BESIDE="$TRIAL/trace" perl -pe 'if (/^#include "(\w+\.h)"/) { local $/; open(my $header, "<", "$ENV{BESIDE}/$1") or die; $_ = <$header>; s/^#pragma once$//m; }' "$TRIAL/trace/Trace.metal"
        } > "$text"
        # the oldest version that compiles it says what the case needs
        for language in 3.1 3.2 4.0 4.1; do
            case " $LANGUAGES " in *" $language "*) ;; *) continue ;; esac
            tried="$language"
            compile "$text" "$language" precise && break
            LIBRARY=""
        done
        if [ -n "$LIBRARY" ]; then
            show_in "$tried" "$label, $tried" trace "$LIBRARY" "$tried" "$scene"
        else
            echo "$label: does not compile:"
            kinds_of_error "$text.$tried.log" 3
        fi
        # a case that compiled in no version was tried in the newest already
        [ "$tried" != "$newest" ] || continue
        if compile "$text" "$newest" precise; then
            show_in "$newest" "$label, $newest" trace "$LIBRARY" "$newest" "$scene"
        else
            echo "$label: does not compile in $newest:"
            kinds_of_error "$text.$newest.log" 3
        fi
    done
}

run() {
    HOSTCXX="$(xcrun -f clang++ 2>/dev/null)"
    if [ -z "$HOSTCXX" ]; then
        echo "there is no C++ compiler. Install one with: xcode-select --install"
        return
    fi
    # a compiler named by its path finds no SDK by itself
    SDKROOT="$(xcrun --sdk macosx --show-sdk-path 2>/dev/null)"
    export SDKROOT
    # prepare.sh reads this
    # shellcheck disable=SC2034
    OFFLINE=""
    DEVICE=""
    LANGUAGES=""
    NEWEST=""
    LIBRARY=""
    TEXT=""
    RUNG=0
    echo "commit $(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo unknown)"
    find_headers
    part_compiler
    if [ -z "$LANGUAGES" ]; then
        echo "no version of Metal's language compiles, so nothing else can be tried:"
        head -n 4 "$WORK"/nothing.metal.*.log | cut -c 1-200
        return
    fi
    part_language
    part_maths
    part_glm
    part_shade
    part_held
    part_translated
    part_edges
    part_trace
    part_whole
    printf '\nEvery log is in %s\n' "$WORK"
}

run 2>&1 | tee "$WORK/findings.txt"
