#!/usr/bin/env bash
# Times moya's two box tests for arm64 against each other: the one the compiler vectorises, which
# moya is built with, and the one written with Advanced SIMD's intrinsics. moya/bench/boxes holds
# the program that times them. It runs on an arm64 Mac, and on arm64 Linux:
#
#   bash scripts/portable/boxes.sh
#
# It builds only the two CPU libraries and the program, and none of the rest of moya. That takes a
# compiler and the headers of glm and NanoVDB, which it fetches at the versions the tree builds
# with. macOS has every tool it needs once Xcode's are installed.
#
# It times a second copy of the compiler's library too. That copy's rate shows how far two runs of
# the same code differ, and a smaller difference between the two box tests means nothing.
#
# Everything it writes goes under out/build/boxes, or the directory V3D_WORK names. The table is
# printed and kept in boxes.md there. Leave the machine alone while it runs, and on mains power.
set -euo pipefail

if [ "$(uname -m)" != arm64 ] && [ "$(uname -m)" != aarch64 ]; then
    echo "This script runs on an arm64 processor." >&2
    exit 2
fi
for tool in c++ curl git jq; do
    if ! command -v "$tool" > /dev/null; then
        echo "$tool is not installed. xcode-select --install gives c++ and git, and Homebrew has jq." >&2
        exit 2
    fi
done

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
src="${V3D_SRC:-$(cd "$here/../.." && pwd)}"
work="${V3D_WORK:-$src/out/build/boxes}"
mkdir -p "$work"

# Fetches a repository at a tag, unless it is there already.
#
# @param 1 the directory
# @param 2 the repository's address
# @param 3 the tag
fetch() {
    if [ "$(cat "$1/fetched.txt" 2>/dev/null)" != "$3" ]; then
        rm -rf "$1"
        git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$3" "$2" "$1"
        echo "$3" > "$1/fetched.txt"
    fi
}

# OpenVDB comes from the tree's overlay port, and glm from vcpkg at the manifest's baseline.
baseline=$(jq -r '."builtin-baseline"' "$src/vcpkg.json")
openvdb=$(jq -r .version "$src/ports/openvdb/vcpkg.json")
glm=$(curl -fsSL "https://raw.githubusercontent.com/microsoft/vcpkg/$baseline/ports/glm/vcpkg.json" | jq -r .version)
fetch "$work/openvdb-$openvdb" https://github.com/AcademySoftwareFoundation/openvdb.git "v$openvdb"
fetch "$work/glm-$glm" https://github.com/g-truc/glm.git "$glm"

if [ "$(uname -s)" = Darwin ]; then
    extension=dylib
    processor=$(sysctl -n machdep.cpu.brand_string)
else
    extension=so
    processor=$(lscpu | sed -n 's/^Model name: *//p' | head -n 1)
fi

# The flags of the tree's Release build. No multiply and add is fused, as in every build of moya.
flags=(-std=c++23 -O3 -DNDEBUG -fPIC -ffp-contract=off -DMOYA_CPU_NEON -I "$src"
    -isystem "$work/glm-$glm" -isystem "$work/openvdb-$openvdb/nanovdb")
hidden=(-shared -fvisibility=hidden -fvisibility-inlines-hidden)
entry="$src/moya/libmoya/device/cpu/Entry.cxx"
c++ "${flags[@]}" "${hidden[@]}" "$entry" -o "$work/compiler.$extension"
c++ "${flags[@]}" "${hidden[@]}" -DMOYA_CPU_NEON_INTRINSICS "$entry" -o "$work/intrinsics.$extension"
cp "$work/compiler.$extension" "$work/compiler_again.$extension"
c++ "${flags[@]}" "$src/moya/bench/boxes/Boxes.cxx" "$src/moya/bench/boxes/Hierarchy.cxx" \
    "$src/moya/bench/Rays.cxx" -o "$work/moya_bench_boxes"

{
    echo "moya_bench_boxes on ${processor:-an unnamed processor}, built by $(c++ --version | sed -n 1p)"
    echo
    "$work/moya_bench_boxes" "$work/compiler.$extension" "$work/intrinsics.$extension" "$work/compiler_again.$extension"
} | tee "$work/boxes.md"
echo
echo "The table is in $work/boxes.md"
