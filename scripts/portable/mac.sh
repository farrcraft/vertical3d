#!/usr/bin/env bash
# Builds one api library's suite on a Mac and runs it under the sanitizers, from packages the Mac
# builds itself. It needs no account and no package feed, and any version of Xcode that builds the
# tree will do. build.sh's libraries stage runs every suite, and in CI takes its packages from the
# feed, which holds them for the one compiler the runner has.
#
#   bash scripts/portable/mac.sh material_materialx materialx
#
# The first argument is the api library. The others are the vcpkg ports it needs besides Boost and
# glm. A second run reuses what the first built. Homebrew's cmake and ninja are all it needs:
#
#   brew install cmake ninja
#
# Everything it writes goes under out/mac, or the directory V3D_WORK names. The full output is in
# <library>.log there, and what matters of it is printed again at the end.
#
# The sanitizers start atos to name the functions in a report, and atos can hang there. The suite
# therefore reports bare addresses, and the script passes them to atos once the suite has ended.
# A suite still running after V3D_SUITE_SECONDS, 120 unless set, is stopped. One that fails runs
# again with AddressSanitizer's container-overflow check off. That check reports a false overflow
# when a string or a vector passes between this tree and a package built without the sanitizer.
set -euo pipefail

if [ "$#" -lt 1 ]; then
    echo "Usage: bash scripts/portable/mac.sh <library> [vcpkg port...]" >&2
    exit 2
fi
if [ "$(uname -s)" != Darwin ]; then
    echo "This script runs on macOS. scripts/portable.cmd builds for Linux." >&2
    exit 2
fi
for tool in c++ cmake git jq ninja; do
    if ! command -v "$tool" > /dev/null; then
        echo "$tool is not installed. Homebrew has cmake, git, jq and ninja, and xcode-select --install gives c++." >&2
        exit 2
    fi
done

library="$1"
shift
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
V3D_SRC=$(cd "$here/../.." && pwd)
V3D_WORK="${V3D_WORK:-$V3D_SRC/out/mac}"
export V3D_SRC V3D_WORK
unset V3D_FEED
manifest="$V3D_WORK/$library-manifest"
build="$V3D_WORK/$library"
log="$V3D_WORK/$library.log"
mkdir -p "$manifest"

# The tree's manifest cut down to Boost, glm and the ports asked for, at the same baseline and with
# the same overlays, in a directory of its own.
jq '{"builtin-baseline": ."builtin-baseline",
     dependencies: ([.dependencies[] | select(type == "string" and (startswith("boost-") or . == "glm"))]
                    + $ARGS.positional | unique)}' \
    "$V3D_SRC/vcpkg.json" --args "$@" > "$manifest/vcpkg.json"
jq --arg src "$V3D_SRC" \
    '."overlay-ports" |= map($src + "/" + .) | ."overlay-triplets" |= map($src + "/" + .)' \
    "$V3D_SRC/vcpkg-configuration.json" > "$manifest/vcpkg-configuration.json"

# shellcheck source=vcpkg.sh
source "$here/vcpkg.sh"

c++ --version
# vcpkg is set by vcpkg.sh
# shellcheck disable=SC2154
cmake -S "$V3D_SRC" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_MANIFEST_DIR="$manifest" \
    -DV3D_BUILD_APPS=OFF \
    -DV3D_BUILD_MOYA=OFF \
    -DV3D_BUILD_TESTS=ON \
    -DV3D_SANITIZE=ON \
    "-DV3D_LIBRARIES=$library"
cmake --build "$build" --target "v3dtest_$library"

suite=$(find "$build/api" -type f -name "v3dtest_$library")
cd "$(dirname "$suite")"

# Runs a command and kills it if it outlives a time limit. macOS has no timeout command.
#
# @param 1 the limit in seconds
# @param ... the command
# @return the command's exit code, or 128 and the signal that ended it, 137 at the limit
limited() {
    # The dollar signs are perl's
    # shellcheck disable=SC2016
    perl -e '
        my $limit = shift;
        my $child = fork;
        if (!$child) { exec @ARGV; exit 127; }
        $SIG{ALRM} = sub { print "=== stopped after $limit seconds\n"; kill 9, $child; };
        alarm $limit;
        until (waitpid($child, 0) == $child) {}
        exit($? & 127 ? 128 + ($? & 127) : $? >> 8);' "$@"
}

# Runs the suite once, with its output added to the log.
#
# @param 1 what sets the run apart, for the log
# @param 2 AddressSanitizer's options
# @return the suite's exit code, as limited returns it
run_suite() {
    local code=0
    echo "=== $1" >> "$log"
    ASAN_OPTIONS="$2" UBSAN_OPTIONS="symbolize=0:print_stacktrace=1" \
        limited "${V3D_SUITE_SECONDS:-120}" \
        "$suite" --detect_memory_leaks=0 --log_level=test_suite >> "$log" 2>&1 || code=$?
    echo "=== exit code $code" >> "$log"
    return "$code"
}

# Names the functions of the suite's own frames in the log, in the order a report lists them. A
# frame gives an offset into the program, and atos takes an address. An arm64 program starts at
# 0x100000000, which some reports have already added.
name_frames() {
    local offset addresses=()
    while read -r offset; do
        if [ "$((offset))" -lt "$((0x100000000))" ]; then
            offset=$((0x100000000 + offset))
        fi
        addresses+=("$(printf '0x%x' "$offset")")
    done < <(sed -nE "s/^ *#[0-9]+ .*v3dtest_${library}[^+)]*\+(0x[0-9a-f]+)\).*/\1/p" "$log" | head -n 60)
    if [ "${#addresses[@]}" -gt 0 ]; then
        limited 60 atos -o "$suite" -arch arm64 "${addresses[@]}" \
            || echo "atos did not name the frames"
    fi
}

: > "$log"
first=0
run_suite "every check on" "symbolize=0" || first=$?
second=
if [ "$first" -ne 0 ]; then
    second=0
    run_suite "container-overflow off" "symbolize=0:detect_container_overflow=0" || second=$?
    { echo "=== the frames, named"; name_frames; } >> "$log" 2>&1
fi

echo
echo "==================== $library"
if [ "$first" -eq 0 ]; then
    echo "The suite passed."
else
    echo "Every check on: exit code $first. Container-overflow off: exit code $second."
    grep -E "ERROR: |runtime error: |SUMMARY: |error: in |Entering test case|=== stopped" "$log" | tail -n 12 || true
    sed -n '/^=== the frames, named/,$p' "$log" | head -n 26
fi
echo "The full output is in $log"
exit "$first"
