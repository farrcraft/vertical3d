#!/usr/bin/env bash
# Fetches KosmicKrisp, the Vulkan driver each macOS app bundle carries, from LunarG's Vulkan SDK:
#
#   bash scripts/portable/driver.sh
#
# The library is kept as driver/libvulkan_kosmickrisp.dylib in the work directory, where whole.sh
# finds it for the install rules. It loads nothing but macOS's own libraries, so it runs from any
# bundle. Homebrew's build of it loads others of Homebrew's, and is of no use in one.
#
# The SDK is a download of about 400 MB, checked against the hash below and removed afterwards. A
# library fetched from the same SDK before is kept. To move to another SDK, change its version and
# hash together, and the tag named in scripts/notices/KosmicKrisp.txt.
#
# V3D_WORK names the work directory, which is the tree's out/mac unless it is set.
set -euo pipefail

version=1.4.370.0
hash=9129b49478ec1712354b67b48bc862875cde6616eb8477a994c41b3d8aac8348

if [ "$(uname -s)" != Darwin ]; then
    echo "This script runs the Vulkan SDK's installer for macOS, on a Mac." >&2
    exit 2
fi

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
work="${V3D_WORK:-$(cd "$here/../.." && pwd)/out/mac}"
kept="$work/driver"
library=libvulkan_kosmickrisp.dylib

if [ -f "$kept/$library" ] && [ "$(cat "$kept/sdk" 2> /dev/null)" = "$hash" ]; then
    echo "KosmicKrisp from Vulkan SDK $version is in $kept"
    exit 0
fi

mkdir -p "$work"
scratch=$(mktemp -d "$work/driver-XXXXXX")
trap 'rm -rf "$scratch"' EXIT

echo "Fetching KosmicKrisp from Vulkan SDK $version"
curl --fail --location --silent --show-error --retry 3 --output "$scratch/sdk.zip" \
    "https://sdk.lunarg.com/sdk/download/$version/mac/vulkansdk-macos-$version.zip"
echo "$hash  $scratch/sdk.zip" | shasum -a 256 -c -
ditto -x -k "$scratch/sdk.zip" "$scratch/installer"

installer=$(find "$scratch/installer" -path '*/Contents/MacOS/vulkansdk*' -type f | head -n 1)
if [ -z "$installer" ]; then
    echo "The SDK holds no installer where one was expected" >&2
    exit 1
fi
# copy_only installs into the directory alone, and changes nothing else on the machine
"$installer" --root "$scratch/sdk" --accept-licenses --default-answer --confirm-command install copy_only=1

found=$(find "$scratch/sdk" -name "$library" -type f | head -n 1)
if [ -z "$found" ]; then
    echo "The SDK installed no $library" >&2
    exit 1
fi
rm -rf "$kept"
mkdir -p "$kept"
cp "$found" "$kept/$library"
echo "$hash" > "$kept/sdk"
echo "KosmicKrisp is in $kept"
