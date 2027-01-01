#!/usr/bin/env bash
# Builds the macOS release on a Mac, tests it, runs every app from its bundle and packs the bundles:
#
#   bash scripts/portable/release.sh
#
# macos.yml runs it for a release's tag, a stage at a time, so each reports its time:
#
#   packages    the Vulkan driver fetched, and vcpkg's packages built from source
#   build       the tree, built in Release with moya's support for OSL
#   test        every suite, run
#   check       the bundles installed, signed ad hoc, and every program run from them
#   archive     the bundles that check installed last, packed into package/ in the work directory,
#               and their signatures verified as they come out of the archive
#
# whole.sh does the first three and bundles.sh the fourth, and each says what it needs. The
# packages take more than two hours the first time. Leave the Mac unlocked and alone while the
# suites and the apps open their windows.
#
# V3D_WHOLE_RELEASE names the version, such as 0.4.0 or 0.4.0-rc.1, which has to be the tree's.
# Unset, the version is a development build's. The archive is named for the version the bundles
# show, as vertical3d-<version>-macos-arm64.tar.gz.
#
# V3D_WORK names the work directory, which is the tree's out/mac unless it is set.
set -euo pipefail

if [ "$(uname -s)" != Darwin ]; then
    echo "This script builds the macOS release, on a Mac." >&2
    exit 2
fi
case "${1:-all}" in
    packages | build | test | check | archive) stages="$1" ;;
    all) stages="packages build test check archive" ;;
    *)
        echo "Unknown stage $1: give packages, build, test, check, archive or nothing" >&2
        exit 2
        ;;
esac
# The configure records the node that draws the icons and writes the notices
if ! command -v node > /dev/null; then
    echo "The build draws the icons and the install writes the notices with Node. Install it with: brew install node" >&2
    exit 2
fi

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
work="${V3D_WORK:-$(cd "$here/../.." && pwd)/out/mac}"
mkdir -p "$work"
work=$(cd "$work" && pwd -P)
export V3D_WORK="$work"
export V3D_WHOLE_RELEASE="${V3D_WHOLE_RELEASE:-dev}"

# Packs the bundles into one archive, unpacks it again, compares the two, and has codesign verify
# each bundle it unpacked. A tar keeps the links and the permissions in a bundle, and Homebrew and
# Finder both open one compressed with gzip.
archive() {
    local bundles="$work/bundles" package="$work/package" scratch="$work/package-unpacked"
    local bundle found version="" file others
    for bundle in "$bundles"/*.app; do
        if [ ! -d "$bundle" ]; then
            echo "There are no bundles in $bundles. The stage check installs them" >&2
            return 1
        fi
        found=$(plutil -extract CFBundleShortVersionString raw "$bundle/Contents/Info.plist")
        if [ "$found" != "${version:-$found}" ]; then
            echo "$(basename "$bundle") shows version $found, and another bundle $version" >&2
            return 1
        fi
        version="$found"
    done
    case "$V3D_WHOLE_RELEASE:$version" in
        dev:*-dev | "$version:$version") ;;
        *)
            echo "The bundles show version $version, and the release is $V3D_WHOLE_RELEASE" >&2
            return 1
            ;;
    esac
    # Finder leaves .DS_Store in a directory it shows. codesign passes over one in a bundle's
    # resources, so it is looked for here
    found=$(find "$bundles" -mindepth 2 \( -name .DS_Store -o -name '._*' \))
    if [ -n "$found" ]; then
        printf 'Finder left files inside a bundle. The stage check installs the bundles again without them:\n%s\n' "$found" >&2
        return 1
    fi
    others=$(find "$bundles" -mindepth 1 -maxdepth 1 ! -name '*.app' ! -name .DS_Store ! -name .localized)
    if [ -n "$others" ]; then
        printf 'The install put more than bundles in %s, and the archive would not hold it:\n%s\n' "$bundles" "$others" >&2
        return 1
    fi
    file="$package/vertical3d-$version-macos-arm64.tar.gz"
    rm -rf "$package" "$scratch"
    mkdir -p "$package" "$scratch"
    # Without the variable, macOS's tar adds a file of extended attributes beside each file that has
    # any
    (cd "$bundles" && COPYFILE_DISABLE=1 tar -czf "$file" -- *.app)
    tar -xzf "$file" -C "$scratch"
    if ! bash "$here/compare.sh" "$bundles" "$scratch"; then
        echo "$file does not hold the bundles as they are, as listed above" >&2
        return 1
    fi
    # The archive leaves extended attributes out, and codesign keeps the signature of a file that is
    # not a program or a library in one. The comparison covers neither those nor permissions.
    for bundle in "$scratch"/*.app; do
        if ! codesign --verify --deep --strict --verbose=2 "$bundle"; then
            echo "The signature of $(basename "$bundle") does not verify once it is unpacked from $file" >&2
            return 1
        fi
    done
    "$scratch/Vertical3D Editor.app/Contents/MacOS/imagetool" --version
    rm -rf "$scratch"
    du -h "$file"
    shasum -a 256 "$file"
}

for stage in $stages; do
    echo "==================== $stage"
    case "$stage" in
        packages | build)
            bash "$here/driver.sh"
            bash "$here/whole.sh" "$stage"
            ;;
        test) bash "$here/whole.sh" test ;;
        check) bash "$here/bundles.sh" check ;;
        archive) archive ;;
    esac
done
