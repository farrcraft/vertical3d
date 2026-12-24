# vcpkg's arm64-osx-release triplet, which builds every package in Release alone, with the compilers
# named by the versions they report rather than by a hash of their binaries. A package's ABI then
# changes when a compiler's version changes, and not when an image is rebuilt around the same
# compiler, so every build with the same compilers reads the same packages. No package holds
# objects built for link-time optimisation, which only the compiler that made them can read.
#
# The deployment target is the oldest macOS a release runs on: the later of the oldest version
# Apple still patches and macOS 26, the first that KosmicKrisp runs on. It rises when Apple stops
# patching it.
#
# V3D_COMPILER_VERSION names the versions: the first line of what CC and then CXX print for
# --version, joined by "; ". A value that names other compilers than the ones CC and CXX run stops
# the build, so the version in the ABI is the one that builds. With it unset, vcpkg hashes the
# compilers as its own triplet does.
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_BUILD_TYPE release)

# oneTBB alone is a shared library. OpenUSD's libraries are shared under every triplet, and each
# would otherwise link a copy of oneTBB in, as moya and hdMoya would. macOS does not merge the
# copies, so a limit on the threads of one would not reach the others.
if(PORT STREQUAL "tbb")
    set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()

set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES arm64)
set(VCPKG_OSX_DEPLOYMENT_TARGET 26.0)

if(NOT "$ENV{V3D_COMPILER_VERSION}" STREQUAL "")
    set(v3d_versions "")
    foreach(v3d_variable IN ITEMS CC CXX)
        set(v3d_compiler "$ENV{${v3d_variable}}")
        if(v3d_compiler STREQUAL "")
            if(v3d_variable STREQUAL "CC")
                set(v3d_compiler cc)
            else()
                set(v3d_compiler c++)
            endif()
        endif()
        execute_process(COMMAND "${v3d_compiler}" --version OUTPUT_VARIABLE v3d_output RESULT_VARIABLE v3d_result)
        if(NOT v3d_result EQUAL 0)
            message(FATAL_ERROR "${v3d_compiler} --version failed, so the triplet cannot check V3D_COMPILER_VERSION")
        endif()
        string(REGEX MATCH "^[^\n]*" v3d_line "${v3d_output}")
        list(APPEND v3d_versions "${v3d_line}")
    endforeach()
    list(JOIN v3d_versions "; " v3d_versions)
    if(NOT v3d_versions STREQUAL "$ENV{V3D_COMPILER_VERSION}")
        message(FATAL_ERROR "V3D_COMPILER_VERSION is \"$ENV{V3D_COMPILER_VERSION}\", but CC and CXX report \"${v3d_versions}\"")
    endif()
    set(VCPKG_DISABLE_COMPILER_TRACKING ON)
endif()
set(VCPKG_ENV_PASSTHROUGH V3D_COMPILER_VERSION)
