# OIDN follows the triplet's linkage. A shared build is three libraries: the API, the core, which
# holds the trained weights, and the CPU device, a module that the core loads from beside itself. An
# executable's imports do not name the module, so whatever carries the core carries it too. A static
# build links all three in.
string(COMPARE EQUAL "${VCPKG_LIBRARY_LINKAGE}" "static" static_lib)

# The release's source archive holds the trained weights, which the repository keeps in a
# submodule that GitHub's archive of a tag leaves out.
vcpkg_download_distfile(archive_path
    URLS "https://github.com/RenderKit/oidn/releases/download/v${VERSION}/oidn-${VERSION}.src.tar.gz"
    FILENAME "oidn-${VERSION}.src.tar.gz"
    SHA512 fee6ff6d8b0b496965ef805e9aa009a087122e26151ef34e0147d7c60fbb8edffb2492d7d0a02ad66e2dec6fd5bbd788598f453936f155e66a4016d7ed858ee3
)
vcpkg_extract_source_archive(SOURCE_PATH
    ARCHIVE "${archive_path}"
    PATCHES
        # OIDN's HIP device compiles its debug build without optimisation, and its kernels then fail
        # on the GPU, so the device is optimised in every configuration
        hip-device-optimised.patch
)

# OIDN's HIP device is a module that OIDN's core loads from beside itself, so the core is a shared
# library under every triplet. A static triplet keeps the API and the CPU device static. ROCm's clang compiles the module. vcpkg
# hands a port no ROCm, so the build that asks for the feature passes its own ROCm's path in
# V3D_HIP_PATH, through VCPKG_KEEP_ENV_VARS. vcpkg does not track that path, so the port records
# the major version of HIP's runtime it was built against, which names the runtime's library, and
# the build checks it against its own.
set(hip_options -DOIDN_DEVICE_HIP=OFF)
if("hip" IN_LIST FEATURES)
    if("$ENV{V3D_HIP_PATH}" STREQUAL "")
        message(FATAL_ERROR "oidn[hip] compiles OIDN's HIP device with the ROCm the V3D_HIP_PATH environment variable names, and it is not set")
    endif()
    file(TO_CMAKE_PATH "$ENV{V3D_HIP_PATH}" rocm)
    # a wheel of ROCm keeps its clang under lib/llvm, and the HIP SDK's installer at its root
    find_program(hip_clang NAMES clang++ PATHS "${rocm}/lib/llvm/bin" "${rocm}/llvm/bin" "${rocm}/bin" NO_DEFAULT_PATH NO_CACHE)
    if(NOT hip_clang)
        message(FATAL_ERROR "oidn[hip] finds no clang++ in the ROCm at ${rocm}")
    endif()
    file(STRINGS "${rocm}/include/hip/hip_version.h" hip_major REGEX "^#define HIP_VERSION_MAJOR ")
    if(NOT hip_major MATCHES "^#define HIP_VERSION_MAJOR ([0-9]+)")
        message(FATAL_ERROR "oidn[hip] finds no HIP_VERSION_MAJOR in ${rocm}/include/hip/hip_version.h")
    endif()
    set(hip_major "${CMAKE_MATCH_1}")
    set(hip_options -DOIDN_DEVICE_HIP=ON "-DROCM_PATH=${rocm}" "-DOIDN_DEVICE_HIP_COMPILER=${hip_clang}")
    set(VCPKG_POLICY_DLLS_IN_STATIC_LIBRARY enabled)
endif()

# OIDN's CUDA device is a module that OIDN's core loads from beside itself, as the HIP device is.
# nvcc compiles it, with the build's own compiler as its host. The module reaches CUDA through the
# driver, which CUDA's cuda.lib loads by name when the device starts. vcpkg hands a port no CUDA
# toolkit, so the build that asks for the feature passes its own toolkit's path in V3D_CUDA_PATH,
# through VCPKG_KEEP_ENV_VARS.
set(cuda_options -DOIDN_DEVICE_CUDA=OFF)
if("cuda" IN_LIST FEATURES)
    if("$ENV{V3D_CUDA_PATH}" STREQUAL "")
        message(FATAL_ERROR "oidn[cuda] compiles OIDN's CUDA device with the CUDA toolkit the V3D_CUDA_PATH environment variable names, and it is not set")
    endif()
    file(TO_CMAKE_PATH "$ENV{V3D_CUDA_PATH}" cuda)
    if(NOT EXISTS "${cuda}/bin/nvcc${VCPKG_HOST_EXECUTABLE_SUFFIX}")
        message(FATAL_ERROR "oidn[cuda] finds no nvcc in the CUDA toolkit at ${cuda}")
    endif()
    set(cuda_options -DOIDN_DEVICE_CUDA=ON -DOIDN_DEVICE_CUDA_API=Driver "-DCUDAToolkit_ROOT=${cuda}")
    set(VCPKG_POLICY_DLLS_IN_STATIC_LIBRARY enabled)
endif()

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        "-DOIDN_STATIC_LIB=${static_lib}"
        -DOIDN_DEVICE_CPU=ON
        -DOIDN_DEVICE_SYCL=OFF
        -DOIDN_DEVICE_METAL=OFF
        ${hip_options}
        ${cuda_options}
        -DOIDN_FILTER_RT=ON
        -DOIDN_FILTER_RTLIGHTMAP=OFF
        -DOIDN_APPS=OFF
        -DOIDN_INSTALL_DEPENDENCIES=OFF
        "-DISPC_EXECUTABLE=${CURRENT_HOST_INSTALLED_DIR}/tools/vcpkg-tool-ispc/bin/ispc${VCPKG_HOST_EXECUTABLE_SUFFIX}"
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH "lib/cmake/OpenImageDenoise-${VERSION}" PACKAGE_NAME OpenImageDenoise)

if("hip" IN_LIST FEATURES)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/OpenImageDenoiseHip.cmake.in" "${CURRENT_PACKAGES_DIR}/share/OpenImageDenoise/OpenImageDenoiseHip.cmake" @ONLY)
endif()
if("cuda" IN_LIST FEATURES)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/OpenImageDenoiseCuda.cmake.in" "${CURRENT_PACKAGES_DIR}/share/OpenImageDenoise/OpenImageDenoiseCuda.cmake" @ONLY)
endif()

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
    "${CURRENT_PACKAGES_DIR}/share/doc"
)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.txt" "${SOURCE_PATH}/third-party-programs.txt")
