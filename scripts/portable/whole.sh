#!/usr/bin/env bash
# Builds the whole tree, the apps and every api library, with the compiler CC and CXX name, and
# runs every suite. The device suites draw with lavapipe, Mesa's software Vulkan driver, and the
# suites that open a window open it on a virtual X display. It runs inside the image the
# Dockerfile in this directory defines, in CI and locally.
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
# directory named for the compiler, so a Clang build and a GCC build sit side by side.
set -euo pipefail

stage="${1:-all}"

# shellcheck source=vcpkg.sh
source /usr/local/bin/v3d-vcpkg

# The directory is named for the C compiler, because a "+" in the path breaks vcpkg: some ports
# match the install path as a regular expression.
build="/work/whole-$(basename "$CC")"

# Configures the build directory. vcpkg installs the manifest's default features first, and every
# build in this image uses a part of those packages, so this install also gives build.sh's stages
# theirs when the same compiler builds them.
configure() {
    "$CXX" --version
    cmake -S /src -B "$build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
        -DV3D_BUILD_APPS=ON \
        -DV3D_BUILD_TESTS=ON \
        "${vcpkg_options[@]}"
}

stage_packages() {
    configure
}

stage_build() {
    configure
    cmake --build "$build"
}

stage_test() {
    # lavapipe is the only driver the loader is offered, so a suite cannot pick up another
    export VK_DRIVER_FILES
    VK_DRIVER_FILES=$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' | head -n 1)
    # The container has no sound server, so SDL plays into its dummy driver, as on a machine with
    # no sound card. SDL wants a runtime directory for the display.
    export SDL_AUDIO_DRIVER=dummy
    export XDG_RUNTIME_DIR=/tmp/xdg-runtime
    mkdir -p -m 700 "$XDG_RUNTIME_DIR"
    # moya's suites render on the CPU and open no window, so ctest runs as many of them at once
    # as the machine has cores. Run one at a time, they take longer than the job's limit. The
    # other suites run one at a time, since the device and window suites share one display and
    # one software driver. Both runs go ahead, so one report names every suite that failed.
    # V3D_WHOLE_MOYA=0 leaves moya's suites out, for a compiler whose other job runs them.
    local failed=0
    if [ "${V3D_WHOLE_MOYA:-1}" != 0 ]; then
        ctest --test-dir "$build" --output-on-failure -L '^moya' -j "$(nproc)" || failed=1
    fi
    # the window manager starts on the virtual display before the suites, and goes with it
    xvfb-run --auto-servernum bash -c "openbox & sleep 1; ctest --test-dir '$build' --output-on-failure -LE '^moya'" || failed=1
    return "$failed"
}

case "$stage" in
    packages | build | test) "stage_$stage" ;;
    all)
        stage_build
        stage_test
        ;;
    *)
        echo "Unknown stage $stage: give packages, build, test or nothing" >&2
        exit 2
        ;;
esac
