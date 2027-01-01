#!/usr/bin/env bash
# Builds the macOS app bundles, installs them, and runs every app from its own:
#
#   bash scripts/portable/bundles.sh          fetch the driver, build the tree, then check
#   bash scripts/portable/bundles.sh check    check what whole.sh built last
#
# The check installs the bundles into bundles/ in the work directory. It checks that each holds
# what it should, names its libraries from @rpath, signs it ad hoc, and has codesign verify it. Then it runs every program through a
# link outside the bundle, as Homebrew's commands do, from another directory. Each app that opens a
# window writes a picture of it, and is started once more as Finder starts it. moya renders and
# denoises a RIB file and a USD file, and the headless editor renders a batch. The check fails when
# a program loads a library from outside its bundle that is not macOS's own. Last, codesign verifies
# each bundle again, since a program that writes into its bundle breaks the signature.
#
# With V3D_WHOLE_RELEASE set, as release.sh sets it, it checks the build that whole.sh makes of a
# release. That one holds OSL, so oslc compiles a shader and oslinfo reads it, and moya renders a
# scene of OSL shaders.
#
# The apps draw with KosmicKrisp, the driver in each bundle. Leave the Mac unlocked and alone while
# they open their windows. A machine whose GPU KosmicKrisp does not run on, such as CI's, sets
# V3D_BUNDLES_LAVAPIPE=1. The apps then draw with Homebrew's lavapipe, and are run once more
# without it, to check that Vulkan's loader opens the driver in the bundle.
#
# It ends by listing what passed and what failed, and where the pictures are. The full output is in
# bundles.log. V3D_WORK names the work directory, which is the tree's out/mac unless it is set.
set -euo pipefail

if [ "$(uname -s)" != Darwin ]; then
    echo "This script installs and runs app bundles on a Mac." >&2
    exit 2
fi
stage="${1:-all}"
case "$stage" in
    all | check) ;;
    *)
        echo "Unknown stage $stage: give check or nothing" >&2
        exit 2
        ;;
esac
if ! command -v node > /dev/null; then
    echo "The build draws the icons and the install writes the notices with Node. Install it with: brew install node" >&2
    exit 2
fi

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
work="${V3D_WORK:-$(cd "$here/../.." && pwd)/out/mac}"
mkdir -p "$work"
work=$(cd "$work" && pwd -P)
release="${V3D_WHOLE_RELEASE:-}"
build="$work/whole-$(basename "${CC:-cc}")"
if [ -n "$release" ]; then
    build="$work/release-$(basename "${CC:-cc}")"
fi
log="$work/bundles.log"

if [ "$stage" = all ]; then
    bash "$here/driver.sh"
    bash "$here/whole.sh" build
fi

bundles="$work/bundles"
links="$work/bundles-links"
pictures="$work/bundles-pictures"
rm -rf "$bundles" "$links" "$pictures"
mkdir -p "$links" "$pictures"
: > "$log"
if ! cmake --install "$build" --prefix "$bundles" >> "$log" 2>&1; then
    tail -n 40 "$log"
    echo "The install failed. The full output is in $log" >&2
    exit 1
fi

editor="Vertical3D Editor.app"
lavapipe=""
if [ "${V3D_BUNDLES_LAVAPIPE:-0}" = 1 ]; then
    lavapipe=$(find "$(brew --prefix mesa)/share/vulkan/icd.d" -name 'lvp_icd*.json' | head -n 1)
    if [ -z "$lavapipe" ]; then
        echo "Homebrew's mesa has no lavapipe here. Install it with: brew install mesa" >&2
        exit 2
    fi
fi
# A driver the shell names would hide the one in the bundle
unset VK_DRIVER_FILES VK_ICD_FILENAMES

{
    echo "macOS $(sw_vers -productVersion), $(sysctl -n machdep.cpu.brand_string)"
    if [ -f "$work/driver/sdk" ]; then
        echo "The driver is from the Vulkan SDK with the hash $(cat "$work/driver/sdk")"
    fi
} | tee -a "$log"

# The Mac does not sleep while this script runs
caffeinate -i -w "$$" &

results=""
failed=0
apps=("$editor" Diorama.app Odyssey.app Pong.app Tetris.app Voxel.app)

# Records whether a check passed, with a note of why it did not
result() {
    local line
    if [ "$2" = 0 ]; then
        line="passed  $1"
    else
        line="FAILED  $1${3:+: $3}"
        failed=1
    fi
    echo "$line" | tee -a "$log"
    results="$results$line
"
}

# Runs a command for at most five minutes. An app that hangs is stopped, with status 124
limited() {
    local pid waited=0 code=0
    "$@" &
    pid=$!
    while kill -0 "$pid" 2> /dev/null; do
        if [ "$waited" -ge 300 ]; then
            kill -9 "$pid" 2> /dev/null || true
            wait "$pid" 2> /dev/null || true
            return 124
        fi
        sleep 1
        waited=$((waited + 1))
    done
    wait "$pid" || code=$?
    return "$code"
}

# Runs a command as limited does, with dyld printing each library it loads. The variable is given to
# the command alone, since limited's own sleep would print its libraries too.
traced() {
    limited env DYLD_PRINT_LIBRARIES=1 "$@"
}

# The libraries a program loaded, by the paths dyld printed into a file. dyld writes a line in
# several pieces, so two programs that print at once mix theirs. The last path on a line is then the
# whole one, or is put together from pieces of two.
loaded() {
    sed -n 's/^.*dyld\[[0-9]*\]: <[^>]*> //p' "$1"
}

# Prints the libraries in a file of dyld's that are not macOS's, the bundle's or lavapipe's. A library
# that was loaded is a file, so a path with nothing at it is two programs' pieces, and is only logged.
outside() {
    local path
    loaded "$1" | sort -u | while IFS= read -r path; do
        case "$path" in
            /usr/lib/* | /System/* | "$2"/* | "$links"/*) continue ;;
            /opt/homebrew/* | /usr/local/*) [ -z "$lavapipe" ] || continue ;;
        esac
        if [ -f "$path" ]; then
            echo "$path"
        else
            echo "Two programs printed at once, and no file is at $path" >> "$log"
        fi
    done
}

# Runs a program of a bundle through a link to it from outside, and checks its exit status, the
# file it was to write, and the libraries it loaded.
#
# $1 names the check, $2 is the bundle, $3 the program, $4 the file it writes, or empty when it
# writes none, and the rest are its arguments
through_link() {
    local name="$1" bundle="$2" program="$3" file="$4" code=0 output strays
    shift 4
    output="$pictures/$(echo "$name" | tr ' ,' '--').txt"
    ln -sfn "$bundles/$bundle/Contents/MacOS/$program" "$links/$program"
    (cd "$pictures" && traced "$links/$program" "$@") > "$output" 2>&1 || code=$?
    {
        echo
        echo "==================== $name"
        grep -v '^dyld\[' "$output" || true
    } >> "$log"
    strays=$(outside "$output" "$bundles/$bundle" | tr '\n' ' ')
    if [ "$code" != 0 ]; then
        result "$name" 1 "it exited with status $code"
    elif [ -n "$file" ] && [ ! -s "$file" ]; then
        result "$name" 1 "it wrote no $file"
    elif [ -z "$(loaded "$output")" ]; then
        result "$name" 1 "dyld did not print what it loaded"
    elif [ -n "$strays" ]; then
        result "$name" 1 "it loaded $strays"
    else
        result "$name" 0
    fi
}

# The files a bundle holds, its Info.plist, and its signature
check_files() {
    local bundle="$1" contents="$bundles/$1/Contents" missing="" file name version code=0 icon
    icon=$(plutil -extract CFBundleIconFile raw "$contents/Info.plist" || true)
    for file in Info.plist Frameworks/libvulkan.1.dylib Frameworks/libvulkan_kosmickrisp.dylib \
        Resources/vulkan/icd.d/libkosmickrisp_icd.json "Resources/$icon.icns" Resources/data/fonts; do
        [ -e "$contents/$file" ] || missing="$missing $file"
    done
    grep -q '^KosmicKrisp$' "$contents/Resources/NOTICES.txt" || missing="$missing NOTICES.txt"
    if [ "$bundle" = "$editor" ]; then
        for file in MacOS/moya MacOS/imagetool MacOS/vertical3d-headless MacOS/moya_cpu_neon.dylib \
            MacOS/hdMoya/hdMoya.so MacOS/hdMoya/plugInfo.json MacOS/materialx Frameworks/usd/plugInfo.json; do
            [ -e "$contents/$file" ] || missing="$missing $file"
        done
        if [ -n "$release" ]; then
            for file in MacOS/moya_osl.dylib MacOS/oslc MacOS/oslinfo MacOS/osl/stdosl.h; do
                [ -e "$contents/$file" ] || missing="$missing $file"
            done
        fi
        # oneTBB runs without its allocator and reports nothing, so its library is looked for
        if [ "$(find "$contents/Frameworks" -name 'libtbbmalloc*.dylib' | wc -l | tr -d ' ')" != 1 ]; then
            missing="$missing libtbbmalloc"
        fi
    fi
    if [ -n "$missing" ]; then
        result "$bundle holds its files" 1 "without$missing"
    else
        result "$bundle holds its files" 0
    fi

    version=$("$bundles/$editor/Contents/MacOS/imagetool" --version | sed -n 's/^imagetool //p' || true)
    # imagetool names the commit it was built from as well, after a "+"
    version=${version%%+*}
    if plutil -lint "$contents/Info.plist" >> "$log" 2>&1 \
        && [ -n "$version" ] && [ "$(plutil -extract CFBundleShortVersionString raw "$contents/Info.plist")" = "$version" ]; then
        result "$bundle's Info.plist holds version $version" 0
    else
        result "$bundle's Info.plist holds version $version" 1
    fi

    # Homebrew renames a library it installs unless its name for itself begins with @rpath, and the
    # bundle's signature would not hold after that. The driver's build may name it otherwise.
    while IFS= read -r file; do
        # otool prints the file's path and then the name, and no name for what is not a library
        name=$(otool -D "$file" | sed -n 2p)
        case "$name" in
            "" | @rpath/*) ;;
            *) install_name_tool -id "@rpath/$(basename "$name")" "$file" >> "$log" 2>&1 || code=$? ;;
        esac
    done < <(find "$contents/Frameworks" "$contents/MacOS" -type f -name '*.dylib')
    result "$bundle's libraries are named from @rpath" "$code" "$(tail -n 1 "$log")"

    # The code inside is signed first, and the bundle's own program with the bundle
    code=0
    {
        find "$contents/Frameworks" "$contents/MacOS" -type f -exec codesign --force --sign - {} \; \
            && codesign --force --sign - "$bundles/$bundle" \
            && codesign --verify --deep --strict --verbose=2 "$bundles/$bundle"
    } >> "$log" 2>&1 || code=$?
    result "$bundle is signed ad hoc, and verifies" "$code" "$(tail -n 1 "$log")"
}

# Checks that an app loaded Vulkan's loader and the driver from its bundle, from what dyld printed.
# dyld prints the file a link leads to, and libvulkan.1.dylib is a link to a name with the whole
# version, so the loader is looked for by the start of its name.
check_driver() {
    local bundle="$1" output="$2" library missing=""
    for library in libvulkan.1. libvulkan_kosmickrisp.dylib; do
        if ! loaded "$output" | grep -F "$bundles/$bundle/Contents/" | grep -F "$library" > /dev/null; then
            missing="$missing $library"
        fi
    done
    if [ -n "$missing" ]; then
        result "$bundle loads its own driver" 1 "it did not load its own$missing"
    else
        result "$bundle loads its own driver" 0
    fi
}

# Runs an app that opens a window: through a link, for its driver, and as Finder starts it. An app
# says why it stopped in its own log and not on the terminal, so what it adds there is kept.
#
# $1 is the bundle, $2 the program, and $3 the app's directory under the user's files
check_app() {
    local bundle="$1" program="$2" output picture before=0
    local own="$HOME/Library/Application Support/Vertical3D/$3/v3d.log"
    # The log holds earlier runs too, so only the lines after its present end are kept
    if [ -f "$own" ]; then
        before=$(wc -l < "$own")
    fi
    picture="$pictures/$program.png"
    if [ -n "$lavapipe" ]; then
        export VK_DRIVER_FILES="$lavapipe"
    fi
    through_link "$program through a link" "$bundle" "$program" "$picture" --capture "$picture"
    unset VK_DRIVER_FILES
    output="$pictures/$program-through-a-link.txt"
    if [ -n "$lavapipe" ]; then
        # No device is found on such a machine, so how the app ends says nothing
        output="$pictures/$program-driver.txt"
        (cd "$pictures" && traced "$links/$program" --capture "$pictures/$program-driver.png") > "$output" 2>&1 || true
    fi
    check_driver "$bundle" "$output"

    picture="$pictures/$program-opened.png"
    local code=0
    limited open -n -W -a "$bundles/$bundle" ${lavapipe:+--env "VK_DRIVER_FILES=$lavapipe"} --args --capture "$picture" >> "$log" 2>&1 || code=$?
    if [ "$code" = 124 ]; then
        # open is stopped, and the app it started is not its child
        pkill -9 -f "$bundles/$bundle/Contents/MacOS/$program" || true
    fi
    if [ -s "$picture" ]; then
        result "$program as Finder starts it" 0
    else
        result "$program as Finder starts it" 1 "open exited with status $code, and there is no picture"
    fi
    {
        echo "-------------------- what $program wrote in its own log"
        tail -n "+$((before + 1))" "$own" || true
    } >> "$log" 2>&1
}

for bundle in "${apps[@]}"; do
    if [ ! -d "$bundles/$bundle" ]; then
        result "$bundle is installed" 1
        continue
    fi
    check_files "$bundle"
done

check_app "$editor" vertical3d Editor
for name in Diorama Odyssey Pong Tetris Voxel; do
    check_app "$name.app" "$(echo "$name" | tr '[:upper:]' '[:lower:]')" "$name"
done

scenes="$bundles/$editor/Contents/Resources/data/moya"
through_link "moya, a RIB file" "$editor" moya "$pictures/moya-rib.png" \
    --file "$scenes/raytrace-scene.rib" --output "$pictures/moya-rib.png" --denoise --silent
through_link "moya, a USD file" "$editor" moya "$pictures/moya-usd.png" \
    --file "$scenes/raytrace-scene.usda" --output "$pictures/moya-usd.png" --denoise --silent
through_link "imagetool" "$editor" imagetool "" --version

# The scene names its shaders by paths relative to the working directory, and moya compiles them
# with the standard headers in the bundle
if [ -n "$release" ]; then
    mkdir -p "$pictures/data"
    cp -R "$here/../../moya/tests/data/osl" "$pictures/data/osl"
    through_link "oslc" "$editor" oslc "$pictures/mottled.oso" \
        -I "$bundles/$editor/Contents/Resources/osl" -o "$pictures/mottled.oso" "$pictures/data/osl/mottled.osl"
    through_link "oslinfo" "$editor" oslinfo "" "$pictures/mottled.oso"
    through_link "moya, OSL shaders" "$editor" moya "$pictures/moya-osl.png" \
        --file "$pictures/data/osl/osl-surfaces.rib" --output "$pictures/moya-osl.png" --silent
fi

# The editor starts moya for each frame of a batch, so a batch that renders shows that it finds it.
# It renders one frame at a time, so that no two moyas print what they load at once.
cat > "$pictures/batch.ts" <<'SCRIPT'
create.poly.cube();
create.perspective.camera({ translation: [0, 0, -6], rotation: [0, 0, 0], fov: 45, extent: 5, near: 0.1, far: 100 });
create.light.distant({ translation: [0, 5, -5], rotation: [45, 0, 0] });
timeline.range({ start: 1, end: 2, rate: 24 });
project.save();
render.batch();
SCRIPT
through_link "vertical3d-headless, a batch" "$editor" vertical3d-headless "" \
    --script "$pictures/batch.ts" --project "$pictures/project" --processes 1
frames=$(find "$pictures/project/renders" -name '*.png' 2> /dev/null | wc -l | tr -d ' ')
if [ "$frames" = 2 ]; then
    result "the batch wrote its two frames" 0
else
    result "the batch wrote its two frames" 1 "it wrote $frames"
fi

# The note is the last line codesign prints, which names a file that changed or the part that does
# not verify
for bundle in "${apps[@]}"; do
    if [ -d "$bundles/$bundle" ]; then
        code=0
        codesign --verify --deep --strict --verbose=2 "$bundles/$bundle" >> "$log" 2>&1 || code=$?
        result "$bundle still verifies after its programs ran" "$code" "$(tail -n 1 "$log")"
    fi
done

echo
echo "==================== the app bundles"
printf '%s' "$results"
echo "The bundles are in $bundles, and the pictures the apps drew in $pictures"
echo "The full output is in $log"
exit "$failed"
