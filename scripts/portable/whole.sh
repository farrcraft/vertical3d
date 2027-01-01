#!/usr/bin/env bash
# Builds the whole tree, the apps and every api library, with the compiler CC and CXX name, and
# runs every suite. The device suites draw with lavapipe, Mesa's software Vulkan driver, and the
# suites that open a window open it on a virtual X display. It runs inside the image the
# Dockerfile in this directory defines, in CI and locally. On macOS it runs on the machine itself,
# with Apple's Clang and libc++, and whole.yml's macos job runs it there:
#
#   bash scripts/portable/whole.sh
#
# One argument names the stage to run, so CI reports the time of each:
#
#   packages    the manifest's vcpkg packages, installed by configuring, with nothing built
#   build       the tree, configured and built
#   test        every suite, run
#
# With no argument the tree is built and every suite run.
#
# The tree is mounted read-only at /src. Everything the build writes goes under /work, in a build
# directory named for the compiler, so a Clang build and a GCC build sit side by side. Outside the
# image, V3D_SRC names the tree and V3D_WORK the directory the build writes to.
#
# On macOS they are the tree this script is in and its out/mac unless they are set. The tools come
# from Homebrew, and the script names those it lacks. A build there does not stop at the first
# source that fails, so one run reports every fault. Each command's output is kept in whole.log
# in the work directory, and what failed is printed again at the end. The window suites open their
# windows on the desktop, so leave the Mac unlocked and alone while they run. The device suites
# draw with Homebrew's lavapipe unless VK_DRIVER_FILES already names a driver.
#
# When a package fails to build, its logs are printed, on a Mac and in the image alike. So is what
# a skipped suite wrote, which says why it was skipped. A skipped suite does not fail the run unless
# V3D_WHOLE_SKIPS is 0, for a machine that has everything the suites need.
#
# On a Mac, V3D_WHOLE_RELEASE builds the tree as a release ships it, in a build directory of its own:
# in Release, with moya's support for OSL, and with every package built in Release alone. It names
# the release's version, such as 0.4.0 or 0.4.0-rc.1, which has to be the tree's. The value dev
# makes the same build with a development build's version. release.sh sets it.
set -euo pipefail

stage="${1:-all}"
macos=0
if [ "$(uname -s)" = Darwin ]; then
    macos=1
fi

# The image installs vcpkg.sh as v3d-vcpkg. Outside it, the script sits beside this one.
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
release="${V3D_WHOLE_RELEASE:-}"
if [ -n "$release" ] && [ "$macos" = 0 ]; then
    echo "V3D_WHOLE_RELEASE builds the macOS release, on a Mac." >&2
    exit 2
fi
helper=/usr/local/bin/v3d-vcpkg
if [ -f "$here/vcpkg.sh" ]; then
    helper="$here/vcpkg.sh"
fi

# What Homebrew gives the build on a Mac: the tools vcpkg builds the packages with, glslc for the
# shaders, lavapipe, and the validation layer the device suites require
if [ "$macos" = 1 ]; then
    export V3D_SRC="${V3D_SRC:-$(cd "$here/../.." && pwd)}"
    export V3D_WORK="${V3D_WORK:-$V3D_SRC/out/mac}"
    if ! command -v c++ > /dev/null || ! command -v brew > /dev/null; then
        echo "This script needs Xcode's command line tools, from xcode-select --install, and Homebrew." >&2
        exit 2
    fi
    missing=""
    # OSL's build needs a newer Bison and Flex than macOS's own
    for formula in autoconf autoconf-archive automake ${release:+bison} cmake ${release:+flex} jq libtool mesa ninja pkgconf python shaderc vulkan-validationlayers; do
        if ! brew list --versions "$formula" > /dev/null; then
            missing="$missing $formula"
        fi
    done
    if [ -n "$missing" ]; then
        echo "Some tools are not installed. Install them with: brew install$missing" >&2
        exit 2
    fi
fi

src="${V3D_SRC:-/src}"
work="${V3D_WORK:-/work}"
cores="${V3D_JOBS:-$(getconf _NPROCESSORS_ONLN)}"
mkdir -p "$work"
log="$work/whole.log"

# What a release's build is configured with beside what every build is. vcpkg deletes each package's
# build tree once it is built, since LLVM's is the largest on the disk.
type=Debug
release_options=()
if [ -n "$release" ]; then
    type=Release
    prerelease=""
    shown=OFF
    if [ "$release" != dev ]; then
        if ! printf '%s\n' "$release" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-rc\.[0-9]+)?$'; then
            echo "V3D_WHOLE_RELEASE is $release, where a version is X.Y.Z or X.Y.Z-rc.N" >&2
            exit 2
        fi
        version=$(sed -n 's/^project ("vertical3d" VERSION \([0-9.]*\))$/\1/p' "$src/CMakeLists.txt")
        if [ "${release%%-*}" != "$version" ]; then
            echo "V3D_WHOLE_RELEASE is $release, and the tree builds ${version:-no version}" >&2
            exit 2
        fi
        case "$release" in *-*) prerelease="${release#*-}" ;; esac
        shown=ON
    fi
    release_options=(
        "-DV3D_RELEASE=$shown"
        "-DV3D_PRERELEASE=$prerelease"
        -DV3D_MOYA_OSL=ON
        -DVCPKG_TARGET_TRIPLET=arm64-osx-release
        -DVCPKG_HOST_TRIPLET=arm64-osx-release
        -DVCPKG_INSTALL_OPTIONS=--clean-buildtrees-after-build
    )
    # Homebrew keeps both off the path
    PATH="$(brew --prefix bison)/bin:$(brew --prefix flex)/bin:$PATH"
    export PATH
fi

# shellcheck source=vcpkg.sh
source "$helper"

# The directory is named for the C compiler, because a "+" in the path breaks vcpkg: some ports
# match the install path as a regular expression.
build="$work/whole-$(basename "${CC:-cc}")"
if [ -n "$release" ]; then
    build="$work/release-$(basename "${CC:-cc}")"
fi

# Configures the build directory. vcpkg installs the manifest's default features first, and every
# build in this image uses a part of those packages, so this install also gives build.sh's stages
# theirs when the same compiler builds them.
#
# vcpkg keeps the list of a failed port's logs until it builds that port again, so the lists an
# earlier run left are removed first.
#
# macOS's own bash is 3.2, which takes an empty array for an unset variable, so the options are
# named only when there are some.
#
# On macOS the install rules put a Vulkan driver in each app bundle, and driver.sh fetches it. A tree
# without it builds and runs its suites as one with it.
#
# vcpkg and vcpkg_options are set by vcpkg.sh
# shellcheck disable=SC2154
configure() {
    local driver="$work/driver/libvulkan_kosmickrisp.dylib"
    if [ "$macos" = 0 ] || [ ! -f "$driver" ]; then
        driver=""
    fi
    "${CXX:-c++}" --version
    rm -f "$vcpkg"/buildtrees/*/error-logs-*.txt
    cmake -S "$src" -B "$build" -G Ninja \
        -DCMAKE_BUILD_TYPE="$type" \
        -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
        -DV3D_BUILD_APPS=ON \
        -DV3D_BUILD_TESTS=ON \
        ${driver:+"-DV3D_VULKAN_DRIVER=$driver"} \
        ${release_options[@]+"${release_options[@]}"} \
        ${vcpkg_options[@]+"${vcpkg_options[@]}"} && return
    package_logs
    return 1
}

# Prints the logs of the packages that failed to build. vcpkg names them in a list in the port's
# build directory. The first errors of a long log are printed, and then its end. CMake's cache and
# its record of the compiler checks are only named, since they are long and seldom hold the error.
package_logs() {
    local list file port lines
    for list in "$vcpkg"/buildtrees/*/error-logs-*.txt; do
        if [ ! -f "$list" ]; then
            continue
        fi
        port=$(basename "$(dirname "$list")")
        while IFS= read -r file; do
            echo
            echo "==================== $port: $file"
            case "$file" in
                *CMakeCache.txt.log | *CMakeConfigureLog.yaml.log) continue ;;
            esac
            if [ ! -f "$file" ]; then
                echo "The log is missing"
                continue
            fi
            lines=$(wc -l < "$file")
            if [ "$lines" -gt 200 ]; then
                grep -n -E "error: |CMake Error|^FAILED: " "$file" | head -n 40 || true
                echo "... the last 200 of $((lines)) lines"
            fi
            tail -n 200 "$file"
        done < "$list"
    done
}

stage_packages() {
    configure
}

stage_build() {
    configure
    if [ "$macos" = 1 ]; then
        cmake --build "$build" -- -k 0
    else
        cmake --build "$build"
    fi
}

# What the run says when a skipped suite fails it. The summary looks for it in the log.
skips_fail="The suites named above were skipped, and V3D_WHOLE_SKIPS=0 makes that a failure"

# Prints what each skipped suite of the last ctest run wrote. A suite that finds no device or no
# window says why and is reported as skipped, and ctest prints the output of a failed suite alone.
# ctest names the skipped suites in one file and keeps every suite's output in another. It fails
# when a suite was skipped and V3D_WHOLE_SKIPS is 0.
skipped() {
    local kept="$build/Testing/Temporary" name
    if [ ! -f "$kept/LastTestsDisabled.log" ]; then
        return
    fi
    sed 's/^[0-9]*://' "$kept/LastTestsDisabled.log" | while IFS= read -r name; do
        echo
        echo "==================== $name was skipped, and wrote:"
        awk -v name="$name" '
            $2 == "Testing:" { suite = $3; output = 0 }
            /^<end of output>/ { output = 0 }
            output && suite == name && !/^-+$/ { print }
            $0 == "Output:" { output = 1 }
        ' "$kept/LastTest.log"
    done
    if [ "${V3D_WHOLE_SKIPS:-1}" = 0 ]; then
        echo
        echo "$skips_fail"
        return 1
    fi
}

stage_test() {
    # lavapipe is the only driver the loader is offered, so a suite cannot pick up another
    if [ "$macos" = 1 ]; then
        export VK_DRIVER_FILES="${VK_DRIVER_FILES:-$(find "$(brew --prefix mesa)/share/vulkan/icd.d" -name 'lvp_icd*.json' | head -n 1)}"
        # The loader does not search Homebrew's directories for layers
        local layers
        layers="$(brew --prefix vulkan-validationlayers)/share/vulkan/explicit_layer.d"
        export VK_ADD_LAYER_PATH="$layers"
        # The layer's manifest names its library without a directory, and macOS does not search
        # Homebrew's for it
        local libraries
        libraries="$(brew --prefix vulkan-validationlayers)/lib"
        export DYLD_FALLBACK_LIBRARY_PATH="$libraries:/usr/local/lib:/usr/lib"
        echo "The Vulkan driver is $VK_DRIVER_FILES"
        # The loader says why it leaves a driver or a layer out, on the suite's error output
        export VK_LOADER_DEBUG="${VK_LOADER_DEBUG:-error,warn}"
    else
        export VK_DRIVER_FILES
        VK_DRIVER_FILES=$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' | head -n 1)
        # SDL wants a runtime directory for the display
        export XDG_RUNTIME_DIR=/tmp/xdg-runtime
        mkdir -p -m 700 "$XDG_RUNTIME_DIR"
    fi
    # The container has no sound server, so SDL plays into its dummy driver, as on a machine with
    # no sound card
    export SDL_AUDIO_DRIVER=dummy
    # moya's suites render on the CPU and open no window, so ctest runs as many of them at once
    # as the machine has cores. Run one at a time, they take longer than the job's limit. The
    # other suites run one at a time, since the device and window suites share one display and
    # one software driver. Both runs go ahead, so one report names every suite that failed. A suite
    # that reaches the limit the build gives every suite, thirty minutes, has hung, and ctest stops
    # it.
    # V3D_WHOLE_MOYA=0 leaves moya's suites out, for a compiler whose other job runs them.
    local failed=0
    local suites=(ctest --test-dir "$build" --output-on-failure)
    if [ "${V3D_WHOLE_MOYA:-1}" != 0 ]; then
        rm -f "$build/Testing/Temporary/LastTestsDisabled.log"
        "${suites[@]}" -L '^moya' -j "$cores" || failed=1
        skipped || failed=1
    fi
    rm -f "$build/Testing/Temporary/LastTestsDisabled.log"
    if [ "$macos" = 1 ]; then
        "${suites[@]}" -LE '^moya' || failed=1
    else
        # the window manager starts on the virtual display before the suites, and goes with it
        xvfb-run --auto-servernum bash -c "openbox & sleep 1; ctest --test-dir '$build' --output-on-failure -LE '^moya'" || failed=1
    fi
    skipped || failed=1
    return "$failed"
}

# Prints what a run on a Mac failed on: the compiler's and the linker's errors, once each, and the
# suites ctest names. The skipped suites are named too when a skip fails the run.
summary() {
    echo
    echo "==================== what failed"
    grep -E "error: |^Undefined symbols|^  \"|ld: |CMake Error|^FAILED: |BUILD_FAILED" "$log" | grep -v "^ld: warning" | awk '!seen[$0]++' | head -n 80 || true
    sed -n '/^The following tests FAILED/,/^Errors while running/p' "$log"
    if grep -qF "$skips_fail" "$log"; then
        grep "^=* .* was skipped, and wrote:" "$log" | sed 's/^=* \(.*\), and wrote:/\1/'
    fi
    echo "The full output is in $log"
}

case "$stage" in
    packages | build | test) stages=("$stage") ;;
    all) stages=(build test) ;;
    *)
        echo "Unknown stage $stage: give packages, build, test or nothing" >&2
        exit 2
        ;;
esac

if [ "$macos" = 0 ]; then
    for each in "${stages[@]}"; do
        "stage_$each"
    done
    exit 0
fi

# The Mac does not sleep while this script runs
caffeinate -i -w "$$" &
: > "$log"
failed=0
for each in "${stages[@]}"; do
    # A build that failed on some sources still made the other suites, which run too. The suites that
    # were not built are reported as failed.
    if [ "$each" = test ] && [ ! -f "$build/CTestTestfile.cmake" ]; then
        break
    fi
    # The stage stops at its first failing command, and the script goes on
    set +e
    (set -e; "stage_$each") 2>&1 | tee -a "$log"
    code=$?
    set -e
    if [ "$code" != 0 ]; then
        failed=1
    fi
done
if [ "$failed" = 0 ] && grep -q "^=* .* was skipped, and wrote:" "$log"; then
    echo "Nothing failed, and the suites named above were skipped. The full output is in $log"
elif [ "$failed" = 0 ]; then
    echo "Everything passed. The full output is in $log"
else
    summary
fi
exit "$failed"
