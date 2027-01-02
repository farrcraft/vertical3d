#!/usr/bin/env bash
# Installs the macOS release with Homebrew on a Mac, and checks what Homebrew installed:
#
#   bash scripts/portable/formula.sh             the archive release.sh packed last
#   bash scripts/portable/formula.sh published   the release the tap's formula names
#
# The first checks the formula of a release before the release is published. It writes the formula
# scripts/formula.ts gives for the archive into a tap of its own on this machine, and runs brew
# style and brew audit --strict on it, as the tap's check workflow does. Then it has the formula
# install the archive from this machine, and takes the formula and its tap away at the end.
#
# The second runs brew install farrcraft/tap/vertical3d, as a user does, and leaves it installed.
#
# Both then check the same:
#
#   - Every file is as it is in the archive. Homebrew rewrites some of the libraries it installs, and
#     a bundle's signature does not hold once a file in it changes.
#   - The formula's own test passes: every command gives the release's version, and codesign verifies
#     each bundle.
#   - moya renders a USD file, and each app that opens a window writes a picture of it, all through
#     the commands Homebrew links.
#
# Each stops when Homebrew has a vertical3d installed already, and changes nothing. Leave the Mac
# unlocked and alone while the apps open their windows. A machine whose GPU KosmicKrisp does not run
# on, such as CI's, sets V3D_BUNDLES_LAVAPIPE=1, and the apps draw with Homebrew's lavapipe.
#
# V3D_WORK names the work directory, which is the tree's out/mac unless it is set. What the apps drew
# is kept in formula-pictures/ there.
set -euo pipefail

if [ "$(uname -s)" != Darwin ]; then
    echo "This script installs the macOS release with Homebrew, on a Mac." >&2
    exit 2
fi
mode="${1:-archive}"
case "$mode" in
    archive | published) ;;
    *)
        echo "Unknown mode $mode: give published or nothing" >&2
        exit 2
        ;;
esac
if ! command -v brew > /dev/null; then
    echo "Homebrew is not installed, or brew is not on the PATH" >&2
    exit 2
fi
if [ "$mode" = archive ] && ! command -v node > /dev/null; then
    echo "scripts/formula.ts writes the formula with Node. Install it with: brew install node" >&2
    exit 2
fi
if brew list --formula --versions vertical3d > /dev/null 2>&1; then
    echo "Homebrew has a vertical3d installed. Remove it first with: brew uninstall vertical3d" >&2
    exit 2
fi

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
work="${V3D_WORK:-$(cd "$here/../.." && pwd)/out/mac}"
mkdir -p "$work"
work=$(cd "$work" && pwd -P)
pictures="$work/formula-pictures"
rm -rf "$pictures"
mkdir -p "$pictures"

# Homebrew neither updates itself nor removes a download between two of the commands below
export HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_CLEANUP=1 HOMEBREW_NO_ENV_HINTS=1

lavapipe=""
if [ "${V3D_BUNDLES_LAVAPIPE:-0}" = 1 ]; then
    lavapipe=$(find "$(brew --prefix mesa)/share/vulkan/icd.d" -name 'lvp_icd*.json' | head -n 1)
    if [ -z "$lavapipe" ]; then
        echo "Homebrew's mesa has no lavapipe here. Install it with: brew install mesa" >&2
        exit 2
    fi
fi

# Homebrew builds with the home directory hidden, so the archive it reads is copied out of it
scratch=$(mktemp -d)
taps="$(brew --repository)/Library/Taps/v3d"
formula=farrcraft/tap/vertical3d
if [ "$mode" = archive ]; then
    formula=v3d/check/vertical3d
fi
# shellcheck disable=SC2329  # the trap below calls it
cleanup() {
    if [ "$mode" = archive ]; then
        brew uninstall --formula --force "$formula" > /dev/null 2>&1 || true
        rm -f "$(brew --cache "$formula" 2> /dev/null)" || true
        brew untrust --formula "$formula" > /dev/null 2>&1 || true
        rm -rf "$taps"
    fi
    rm -rf "$scratch"
}
trap cleanup EXIT

# Runs one of Homebrew's developer commands. Without the variable, the first turns Homebrew's
# developer mode on for good.
developer() {
    HOMEBREW_DEVELOPER=1 brew "$@"
}

if [ "$mode" = archive ]; then
    count=0
    for file in "$work"/package/vertical3d-*-macos-arm64.tar.gz; do
        if [ -f "$file" ]; then
            archive="$file"
            count=$((count + 1))
        fi
    done
    if [ "$count" != 1 ]; then
        echo "One archive was expected in $work/package, and there are $count. release.sh packs it" >&2
        exit 2
    fi
    rm -rf "$taps"
    mkdir -p "$taps/homebrew-check/Formula"
    written="$taps/homebrew-check/Formula/vertical3d.rb"

    echo "==================== the formula's style and audit"
    node "$here/../formula.ts" "$archive" "$written"
    # Homebrew loads a formula of another's tap only once it is trusted. An install by the full name
    # trusts it, and an audit does not.
    brew trust --formula "$formula"
    developer style "$formula"
    developer audit --strict "$formula"

    cp "$archive" "$scratch/"
    node "$here/../formula.ts" "$archive" "$written" --url "file://$scratch/$(basename "$archive")"
fi

echo "==================== the install"
brew install --formula "$formula"
brew list --formula --versions vertical3d

echo "==================== the files Homebrew installed"
installed="$(brew --prefix "$formula")/libexec"
mkdir "$scratch/archive"
tar -xzf "$(brew --cache "$formula")" -C "$scratch/archive"
if ! bash "$here/compare.sh" "$scratch/archive" "$installed"; then
    echo "Homebrew installed other files than the archive holds, as listed above" >&2
    exit 1
fi
echo "Every file is as it is in the archive"

echo "==================== the formula's test"
developer test --verbose "$formula"

echo "==================== the apps"
commands="$(brew --prefix)/bin"
# A driver the shell names would hide the one in the bundle
unset VK_DRIVER_FILES VK_ICD_FILENAMES
if [ -n "$lavapipe" ]; then
    export VK_DRIVER_FILES="$lavapipe"
fi
# The Mac does not sleep while this script runs
caffeinate -i -w "$$" &
failed=0
# Runs a command that writes a picture, for at most five minutes, from a directory that holds nothing
draws() {
    local name="$1" code=0
    shift
    (cd "$pictures" && perl -e 'alarm 300; exec @ARGV or exit 127' "$commands/$name" "$@") > "$pictures/$name.txt" 2>&1 || code=$?
    if [ "$code" = 0 ] && [ -s "$pictures/$name.png" ]; then
        echo "passed  $name"
    else
        echo "FAILED  $name: it exited with status $code. What it printed is in $pictures/$name.txt"
        failed=1
    fi
}
scene="$installed/Vertical3D Editor.app/Contents/Resources/data/moya/raytrace-scene.usda"
draws moya --file "$scene" --output "$pictures/moya.png" --denoise --silent
for name in vertical3d diorama odyssey pong tetris voxel; do
    draws "$name" --capture "$pictures/$name.png"
done

echo "==================== the files after the apps ran"
if ! bash "$here/compare.sh" "$scratch/archive" "$installed"; then
    echo "An app changed a file of its bundle, as listed above" >&2
    failed=1
fi
exit "$failed"
