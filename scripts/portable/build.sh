#!/usr/bin/env bash
# Builds and tests the api libraries that need neither a window nor a device, the cases of
# api/render that need neither, and moya, with Clang on Linux and under the sanitizers, and fuzzes
# the fuzz targets. It runs inside the image the Dockerfile in this directory defines, in CI and
# locally. On macOS it runs on the machine itself, with Apple's Clang and libc++, and portable.yml's
# macos job runs its libraries stage there.
#
# One argument names the stage to run, so CI runs each stage in a job of its own:
#
#   libraries   the api libraries, built and their suites run
#   render      the suite render of api/render, built and run
#   moya        moya, built and its suite run
#   rgb         moya's RGB build, built and its suite run
#   fuzz        the fuzz targets, built alone and each one fuzzed
#   threads     the editor's evaluator and its cases, built and run under the thread sanitizer
#   hip         moya's HIP back end, built and its suite run, with no GPU
#   cuda        moya's CUDA back end, built and its suite run, with no GPU
#   moya-packages
#               the vcpkg packages of the moya stage, installed by configuring, with nothing
#               built
#   hip-packages, cuda-packages
#               the toolkit and the vcpkg packages of the hip or cuda stage, installed by
#               configuring, with nothing built
#
# With no argument every stage but threads and those of the GPU back ends runs, one after another.
# The threads stage needs a container that is given more than the others, as stage_threads says.
# hip.yml runs the hip stages, cuda.yml the cuda stages, and portable.yml the others. On arm64,
# portable.yml runs the moya stage alone, and packages.yml installs its packages with the
# moya-packages stage.
#
# The tree is mounted read-only at /src. Everything the build writes goes under /work: the
# vcpkg checkout, the binary cache, a build directory for each stage and the fuzzing corpus.
# Outside the image, V3D_SRC names the tree and V3D_WORK the directory the build writes to.
# VCPKG_DEFAULT_BINARY_CACHE moves the binary cache somewhere else. In CI the packages come from
# the feed V3D_FEED names instead, as vcpkg.sh describes.
set -euo pipefail

src="${V3D_SRC:-/src}"
work="${V3D_WORK:-/work}"
stage="${1:-all}"
cores="${V3D_JOBS:-$(getconf _NPROCESSORS_ONLN)}"

# What OpenUSD allocates once and never frees is not reported as a leak. Every program a stage
# runs reads the suppressions, the moya.exe a suite starts included.
export LSAN_OPTIONS="suppressions=$src/scripts/portable/lsan.supp"

# libc++ marks a vector's unused capacity so that AddressSanitizer reports a read of it. The vcpkg
# packages are not instrumented, so a vector one of them changes keeps old marks, and the tree's
# next read of it is a false report. A report exits rather than aborts, as it does by default on
# Linux: on macOS a suite that aborted with a report hung.
export ASAN_OPTIONS="detect_container_overflow=0:abort_on_error=0"

# The image installs vcpkg.sh as v3d-vcpkg. Outside it, the script sits beside this one.
here=$(dirname "${BASH_SOURCE[0]}")
if [ -f "$here/vcpkg.sh" ]; then
    # shellcheck source=vcpkg.sh
    source "$here/vcpkg.sh"
else
    # shellcheck source=vcpkg.sh
    source /usr/local/bin/v3d-vcpkg
fi

"${CXX:-c++}" --version

# Configures a build directory under the sanitizers. The manifest's default features are moya's
# packages, the window, the device, the audio and OpenUSD. Most stages use only moya's, so the rest
# are left out and never built. A stage that needs another feature names it in its options, which
# come last and so replace moya's. The tree is built under AddressSanitizer and the undefined
# behaviour sanitizer, so every test and fuzz target runs under both.
#
# @param 1 the build directory
# @param ... the options that set the stage apart
configure() {
    local build="$1"
    shift
    cmake -S "$src" -B "$build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON \
        -DVCPKG_MANIFEST_FEATURES=moya \
        -DV3D_BUILD_APPS=OFF \
        -DV3D_BUILD_TESTS=ON \
        -DV3D_SANITIZE=ON \
        "${vcpkg_options[@]}" \
        "$@"
}

# The libraries whose closure names neither SDL3, Vulkan nor OpenUSD. interchange_gltf brings
# material_materialx, whose MaterialX is one of moya's packages. ctest runs as many suites at once
# as the machine has cores. The slowest suite takes about ten seconds, so one that runs for five
# minutes has hung. The configure gives each suite that limit, at which ctest stops it and prints
# what it wrote.
stage_libraries() {
    local libraries="asset;asset_media;brep;curve;database;ecs;event;font;grid;image;interchange;interchange_gltf;interchange_rig;log;rib;type"
    configure "$work/build" -DV3D_BUILD_MOYA=OFF -DV3D_TEST_TIMEOUT=300 "-DV3D_LIBRARIES=$libraries"
    cmake --build "$work/build"
    ctest --test-dir "$work/build" --output-on-failure -j "$cores"
}

# The suite render, whose cases need no window and no device. Its library links SDL3 and Vulkan,
# which the manifest's platform feature holds, so the stage installs that feature in place of
# moya's. Only this suite is built, since the others of api/render need a device or a window. The
# stage fails if ctest finds no suite of that name. The suite takes a few seconds, so one that runs
# for five minutes has hung.
stage_render() {
    configure "$work/render" -DVCPKG_MANIFEST_FEATURES=platform -DV3D_BUILD_MOYA=OFF \
        -DV3D_TEST_TIMEOUT=300 -DV3D_LIBRARIES=render
    cmake --build "$work/render" --target v3dtest_render
    ctest --test-dir "$work/render" -R '^render$' --no-tests=error --output-on-failure
}

# Configures a build directory for moya, which installs its vcpkg packages. The configure adds the
# api libraries moya links, whose own suites the libraries stage runs.
#
# @param 1 the build directory
# @param ... the options that set the build apart
configure_moya() {
    local build="$1"
    shift
    configure "$build" -DV3D_BUILD_MOYA=ON "-DV3D_LIBRARIES=log" "$@"
}

# Builds everything under moya/ and runs moya's suite. The slowest part takes about twelve minutes
# in CI, and ctest stops one at the limit the build gives every suite, thirty minutes.
#
# @param 1 the build directory
# @param ... the options that set the build apart
build_moya() {
    local build="$1"
    configure_moya "$@"
    cmake --build "$build" --target moya/all
    ctest --test-dir "$build/moya" --output-on-failure -j "$cores"
}

stage_moya() {
    build_moya "$work/moya"
}

# moya's RGB build, whose colour is ACEScg's three channels rather than four wavelengths, so that
# both colour types keep building and moya's suite passes in each.
stage_rgb() {
    build_moya "$work/rgb" -DV3D_MOYA_RGB=ON
}

# The fuzz targets are built alone, instrumented for libFuzzer, from the libraries that declare
# one. Each target runs for FUZZ_SECONDS, starting from its fixtures. What it finds that reaches
# new code is kept under $work/corpus, so a local run carries on from the last one. A target that
# fails leaves the input that caused it under $work/crashes, and the others are still fuzzed. The
# stage then fails and names each target that did. The input belongs in the library's tests once
# the fault is fixed.
stage_fuzz() {
    configure "$work/fuzz" -DV3D_BUILD_MOYA=OFF -DV3D_FUZZ=ON "-DV3D_LIBRARIES=image;image_production;rib"
    # Each ctest entry fuzz_<name> runs the target v3dfuzz_<name> over its corpus. ctest names
    # a target's program only once it is built.
    local names
    mapfile -t names < <(ctest --test-dir "$work/fuzz" -L '^fuzz$' --show-only=json-v1 \
        | jq -r '.tests[].name | ltrimstr("fuzz_")')
    cmake --build "$work/fuzz" --target "${names[@]/#/v3dfuzz_}"

    local fuzz_seconds="${FUZZ_SECONDS:-60}"
    local name command failed=()
    for name in "${names[@]}"; do
        # the program, then -runs=0, then the corpus directories
        mapfile -t command < <(ctest --test-dir "$work/fuzz" -R "^fuzz_${name}\$" --show-only=json-v1 \
            | jq -r '.tests[0].command[]')
        mkdir -p "$work/corpus/v3dfuzz_$name" "$work/crashes"
        if ! "${command[0]}" -max_total_time="$fuzz_seconds" -print_final_stats=1 \
            -artifact_prefix="$work/crashes/v3dfuzz_$name-" "$work/corpus/v3dfuzz_$name" "${command[@]:2}"; then
            failed+=("$name")
        fi
    done
    if [ "${#failed[@]}" -gt 0 ]; then
        echo "These fuzz targets failed, and left their inputs under $work/crashes: ${failed[*]}" >&2
        exit 1
    fi
}

# The editor's evaluator and the cases that run it on many threads, under ThreadSanitizer. The
# project beside this script names what it is built from. It is not configured as the other stages
# are, because ThreadSanitizer cannot be used with the sanitizers they turn on. The cases run
# THREADS_ROUNDS times, since a race shows only when the threads meet in the wrong order.
#
# ThreadSanitizer turns off the randomizing of addresses before it starts, which Docker's default
# profile refuses. The container is run with --security-opt seccomp=unconfined.
stage_threads() {
    local build="$work/threads"
    # vcpkg_options is set by vcpkg.sh
    cmake -S "$src/scripts/portable/threads" -B "$build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_MANIFEST_DIR="$src" \
        -DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON \
        "${vcpkg_options[@]}"
    cmake --build "$build"
    ctest --test-dir "$build" --output-on-failure --repeat "until-fail:${THREADS_ROUNDS:-10}"
}

# Installs ROCm from AMD's Python wheels, at ROCM_VERSION, under $work the first time, and
# configures the HIP build directory, which installs its vcpkg packages. OIDN's HIP device is one of
# them, and it builds with ROCm's clang.
configure_hip() {
    local version="${ROCM_VERSION:-10.2.0}"
    local index="${ROCM_INDEX:-https://stable.repo.amd.com/rocm/whl-next/}"
    local venv="$work/rocm-$version"
    if [ ! -x "$venv/bin/rocm-sdk" ]; then
        rm -rf "$venv"
        python3 -m venv "$venv"
        "$venv/bin/pip" install --no-cache-dir --disable-pip-version-check --index-url "$index" "rocm[devel]==$version"
    fi
    local rocm
    rocm=$("$venv/bin/rocm-sdk" path --root)
    "$rocm/lib/llvm/bin/clang++" --version

    configure "$work/hip" -DV3D_BUILD_MOYA=ON "-DV3D_LIBRARIES=log" -DV3D_MOYA_HIP=ON "-DV3D_HIP_PATH=$rocm"
}

# moya's HIP back end, built with Clang for the host and with ROCm's clang for the GPU's kernels. No
# GPU is present, so the HIP suite has to skip and say why, and moya asked for the GPU renders on
# the CPU. A suite that exits anything but 77 or zero has failed.
stage_hip() {
    local build="$work/hip"
    configure_hip
    cmake --build "$build" --target moya/all

    local skipped=0
    (cd "$build/moya/tests" && ./v3dtest_moya_hip) || skipped=$?
    if [ "$skipped" -ne 77 ] && [ "$skipped" -ne 0 ]; then
        echo "The HIP suite exited $skipped" >&2
        exit 1
    fi
    (cd "$build/moya" && ./moya --file data/moya/raytrace-scene.rib --output "$build/moya.png" --device gpu)
    test -f "$build/moya.png"
}

# Installs the CUDA toolkit and configures the CUDA build directory, which installs its vcpkg
# packages. OIDN's CUDA device is one of them, and it builds with nvcc. The toolkit comes from
# NVIDIA's redistributable archives: those of CUDA_COMPONENTS, at the release CUDA_RELEASE names,
# each checked against the sha256 its release's manifest gives. They are unpacked into one
# directory under $work the first time.
configure_cuda() {
    local release="${CUDA_RELEASE:-13.5.0}"
    local components="${CUDA_COMPONENTS:-cuda_nvcc cuda_cudart cuda_crt libnvvm cccl}"
    local redist=https://developer.download.nvidia.com/compute/cuda/redist
    local cuda="$work/cuda-toolkit"
    if [ "$(cat "$cuda/installed.txt" 2>/dev/null)" != "$release $components" ]; then
        rm -rf "$cuda"
        mkdir -p "$cuda"
        local manifest component path sum
        manifest=$(curl -fsSL "$redist/redistrib_$release.json")
        for component in $components; do
            path=$(jq -er --arg c "$component" '.[$c]["linux-x86_64"].relative_path' <<< "$manifest")
            sum=$(jq -er --arg c "$component" '.[$c]["linux-x86_64"].sha256' <<< "$manifest")
            curl -fsSL -o "$work/cuda-archive.tar.xz" "$redist/$path"
            echo "$sum  $work/cuda-archive.tar.xz" | sha256sum --check --quiet
            tar -xJf "$work/cuda-archive.tar.xz" -C "$cuda" --strip-components=1
        done
        rm -f "$work/cuda-archive.tar.xz"
        # nvcc links from lib64, which NVIDIA's installer makes a link to lib and the archives lack
        ln -s lib "$cuda/lib64"
        echo "$release $components" > "$cuda/installed.txt"
    fi
    "$cuda/bin/nvcc" --version

    configure "$work/cuda" -DV3D_BUILD_MOYA=ON "-DV3D_LIBRARIES=log" -DV3D_MOYA_CUDA=ON "-DV3D_CUDA_PATH=$cuda"
}

# moya's CUDA back end, built with Clang for the host and with nvcc for the GPU's programs. No GPU
# is present, so the CUDA suite has to skip and say why, and moya asked for the GPU renders on the
# CPU. A suite that exits anything but 77 or zero has failed.
stage_cuda() {
    local build="$work/cuda"
    configure_cuda
    cmake --build "$build" --target moya/all

    local skipped=0
    (cd "$build/moya/tests" && ./v3dtest_moya_cuda) || skipped=$?
    if [ "$skipped" -ne 77 ] && [ "$skipped" -ne 0 ]; then
        echo "The CUDA suite exited $skipped" >&2
        exit 1
    fi
    (cd "$build/moya" && ./moya --file data/moya/raytrace-scene.rib --output "$build/moya.png" --device gpu)
    test -f "$build/moya.png"
}

case "$stage" in
    libraries | render | moya | rgb | fuzz | threads | hip | cuda) "stage_$stage" ;;
    moya-packages) configure_moya "$work/moya" ;;
    hip-packages) configure_hip ;;
    cuda-packages) configure_cuda ;;
    all)
        stage_libraries
        stage_render
        stage_moya
        stage_rgb
        stage_fuzz
        ;;
    *)
        echo "Unknown stage $stage: give libraries, render, moya, rgb, fuzz, threads, hip, cuda, moya-packages, hip-packages, cuda-packages or nothing" >&2
        exit 2
        ;;
esac
