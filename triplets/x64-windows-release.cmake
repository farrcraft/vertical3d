# vcpkg's x64-windows-release triplet, which builds every package in Release alone, with the
# compiler named by its MSVC tools version rather than by a hash of cl.exe. A package's ABI then
# changes when the tools version changes, and not when a runner image replaces cl.exe under the
# same version, so every build on one tools version reads the same packages. MSVC keeps binary
# compatibility within a tools version except for objects built with /GL, so no package is built
# with /GL or with link-time code generation.
#
# VCToolsVersion, which a developer prompt sets, names the version, and the toolset is pinned to
# it, so the version in the ABI is the one that builds. With it unset, vcpkg hashes cl.exe as its
# own triplet does.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE dynamic)
set(VCPKG_BUILD_TYPE release)
set(VCPKG_PROVIDED_FORTRAN ON)

if(NOT "$ENV{VCToolsVersion}" STREQUAL "")
    set(VCPKG_PLATFORM_TOOLSET_VERSION "$ENV{VCToolsVersion}")
    set(VCPKG_DISABLE_COMPILER_TRACKING ON)
endif()
set(VCPKG_ENV_PASSTHROUGH VCToolsVersion)
