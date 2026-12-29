#!/usr/bin/env bash
# Checks vcpkg out at the manifest's baseline under /work, for the scripts beside this one to
# source. Outside the image, V3D_SRC names the tree in place of /src, and V3D_WORK the directory
# in place of /work. It sets vcpkg to the checkout, VCPKG_DEFAULT_BINARY_CACHE to the binary
# cache, and V3D_COMPILER_VERSION to the compilers' versions, and points vcpkg at the package feed
# when one is named. vcpkg_options holds the options each configure passes on to vcpkg.
#
# vcpkg resolves the baseline in vcpkg.json against the checkout that runs the install, so the
# checkout is the baseline commit itself. With no version overrides, that commit holds every
# port the install reads. A checkout already at the baseline is kept.

export VCPKG_DEFAULT_BINARY_CACHE="${VCPKG_DEFAULT_BINARY_CACHE:-${V3D_WORK:-/work}/vcpkg-cache}"
mkdir -p "$VCPKG_DEFAULT_BINARY_CACHE"

# V3D_JOBS limits how many jobs the build of a package, cmake --build and ctest run at once. Unset,
# each uses every core.
if [ -n "${V3D_JOBS:-}" ]; then
    export VCPKG_MAX_CONCURRENCY="$V3D_JOBS" CMAKE_BUILD_PARALLEL_LEVEL="$V3D_JOBS"
fi

baseline=$(jq -r '."builtin-baseline"' "${V3D_SRC:-/src}/vcpkg.json")
vcpkg="${V3D_WORK:-/work}/vcpkg"
if [ "$(git -C "$vcpkg" rev-parse HEAD 2>/dev/null)" != "$baseline" ] || [ ! -x "$vcpkg/vcpkg" ]; then
    rm -rf "$vcpkg"
    git init --quiet "$vcpkg"
    git -C "$vcpkg" fetch --quiet --depth 1 https://github.com/microsoft/vcpkg.git "$baseline"
    git -C "$vcpkg" checkout --quiet --detach FETCH_HEAD
    "$vcpkg/bootstrap-vcpkg.sh" -disableMetrics
fi

# The compilers' versions, which the repository's x64-linux triplet hashes into every package's ABI
# in place of the compilers' binaries. The triplet stops the build if they are not what CC and CXX
# report.
V3D_COMPILER_VERSION="$("${CC:-cc}" --version | head -n 1); $("${CXX:-c++}" --version | head -n 1)"
export V3D_COMPILER_VERSION

# V3D_FEED names the NuGet feed that holds the packages, and V3D_FEED_USER and V3D_FEED_TOKEN the
# account that reads it. With it set, vcpkg reads the feed and nothing else, and writes to it as
# well when V3D_FEED_ACCESS is readwrite. nuget.exe runs under Mono, and keeps the credentials in
# the user's NuGet configuration, where it matches them to the feed by its address.
#
# A feed that is only read is the only place packages come from: vcpkg builds none, so a package
# the feed lacks stops the configure at once and names itself.
vcpkg_options=()
if [ -n "${V3D_FEED:-}" ]; then
    access="${V3D_FEED_ACCESS:-read}"
    nuget=$("$vcpkg/vcpkg" fetch nuget | tail -n 1)
    mono "$nuget" sources remove -Name v3d-feed -NonInteractive > /dev/null 2>&1 || true
    mono "$nuget" sources add -Name v3d-feed -Source "$V3D_FEED" -StorePasswordInClearText \
        -UserName "$V3D_FEED_USER" -Password "$V3D_FEED_TOKEN" -NonInteractive > /dev/null
    if [ "$access" = readwrite ]; then
        mono "$nuget" setapikey "$V3D_FEED_TOKEN" -Source "$V3D_FEED" -NonInteractive > /dev/null
    else
        vcpkg_options=(-DVCPKG_INSTALL_OPTIONS=--only-binarycaching)
    fi
    export VCPKG_BINARY_SOURCES="clear;nuget,$V3D_FEED,$access;nugettimeout,3600"
fi
