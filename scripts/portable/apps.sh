#!/usr/bin/env bash
# Starts each app on a Mac, one after another, for a person to look at. The apps are the ones
# whole.sh built, and they draw with KosmicKrisp, the driver a macOS release carries:
#
#   bash scripts/portable/apps.sh               every app that opens a window
#   bash scripts/portable/apps.sh pong voxel    those apps alone
#
# Use each app for a moment and quit it, and the next one starts. After each one the script asks
# whether it looked right. It ends by printing, for each app, the answer, the exit code, the device
# it drew with, and what Vulkan's validation layer reported. The same is kept in apps.log in the
# work directory.
#
# V3D_WORK names the directory whole.sh built in, which is the tree's out/mac unless it is set.
# VK_DRIVER_FILES names another driver. The script fails when an app fails, draws with no device,
# runs without the validation layer, gives a validation error, or is said to look wrong.
set -euo pipefail

if [ "$(uname -s)" != Darwin ]; then
    echo "This script runs the apps on a Mac." >&2
    exit 2
fi

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
work="${V3D_WORK:-$(cd "$here/../.." && pwd)/out/mac}"
build="$work/whole-$(basename "${CC:-cc}")"
report="$work/apps.log"

for formula in mesa vulkan-validationlayers; do
    if ! brew list --versions "$formula" > /dev/null; then
        echo "Install what is missing with: brew install $formula" >&2
        exit 2
    fi
done

if [ -z "${VK_DRIVER_FILES:-}" ]; then
    VK_DRIVER_FILES=$(find "$(brew --prefix mesa)/share/vulkan/icd.d" -name 'kosmickrisp*.json' | head -n 1)
    if [ -z "$VK_DRIVER_FILES" ]; then
        echo "Homebrew's mesa has no KosmicKrisp here. It needs macOS 26 and Apple Silicon." >&2
        exit 2
    fi
fi
export VK_DRIVER_FILES

# The loader does not search Homebrew's directories for layers, and the layer's manifest names its
# library without a directory
layers=$(brew --prefix vulkan-validationlayers)
export VK_ADD_LAYER_PATH="$layers/share/vulkan/explicit_layer.d"
export DYLD_FALLBACK_LIBRARY_PATH="$layers/lib:/usr/local/lib:/usr/lib"

# Prints an app's executable and the name its log is kept under
app() {
    case "$1" in
        pong) echo "demos/pong/pong Pong" ;;
        tetris) echo "demos/tetris/tetris Tetris" ;;
        voxel) echo "demos/voxel/voxel Voxel" ;;
        odyssey) echo "demos/odyssey/odyssey Odyssey" ;;
        diorama) echo "demos/diorama/diorama Diorama" ;;
        vertical3d) echo "vertical3d/vertical3d Editor" ;;
        *) return 1 ;;
    esac
}

if [ "$#" = 0 ]; then
    set -- pong tetris voxel odyssey diorama vertical3d
fi
for name in "$@"; do
    if ! found=$(app "$name"); then
        echo "Unknown app $name: give pong, tetris, voxel, odyssey, diorama or vertical3d" >&2
        exit 2
    fi
    if [ ! -x "$build/${found% *}" ]; then
        echo "$name is not built. Build it with: bash scripts/portable/whole.sh build" >&2
        exit 2
    fi
done

{
    echo "The Vulkan driver is $VK_DRIVER_FILES"
    echo "macOS $(sw_vers -productVersion), $(brew list --versions mesa)"
} | tee "$report"

failed=0
for name in "$@"; do
    found=$(app "$name")
    log="$HOME/Library/Application Support/Vertical3D/${found#* }/v3d.log"
    # The log holds earlier runs too, so only the lines after its present end are read
    before=0
    if [ -f "$log" ]; then
        before=$(wc -l < "$log")
    fi

    echo
    echo "Starting $name. Use it for a moment, and quit it to go on"
    code=0
    "$build/${found% *}" || code=$?
    printf 'Did %s look right? [y/n, and a note if you like] ' "$name"
    answer=""
    read -r answer || true

    lines=""
    if [ -f "$log" ]; then
        lines=$(tail -n "+$((before + 1))" "$log")
    fi
    device=$(printf '%s\n' "$lines" | sed -n 's/.*Using vulkan device //p' | tail -n 1)
    reported=$(printf '%s\n' "$lines" | grep -E '\[(warning|error|critical)\]' || true)
    good=1
    if [ "$code" != 0 ] || [ -z "$device" ]; then
        good=0
    fi
    if ! printf '%s\n' "$lines" | grep "validation on" > /dev/null; then
        good=0
    fi
    if printf '%s\n' "$reported" | grep '\[error\].*vulkan: ' > /dev/null; then
        good=0
    fi
    case "$answer" in
        [Yy]*) ;;
        *) good=0 ;;
    esac
    if [ "$good" = 0 ]; then
        failed=1
    fi

    {
        echo
        if [ "$good" = 1 ]; then
            echo "==================== $name passed"
        else
            echo "==================== $name did not pass"
        fi
        echo "looked right: ${answer:-no answer}"
        echo "exit code: $code"
        echo "device: ${device:-none}"
        printf '%s\n' "$lines" | grep -E 'Created vulkan instance|Passing over' || true
        if [ -n "$reported" ]; then
            echo "warnings and errors, $(printf '%s\n' "$reported" | wc -l | tr -d ' ') lines, the first 20:"
            printf '%s\n' "$reported" | head -n 20 | cut -c1-600
        else
            echo "no warnings or errors"
        fi
    } >> "$report"
done

echo
cat "$report"
echo
echo "This report is in $report"
exit "$failed"
