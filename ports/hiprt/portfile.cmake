# HIP RT reaches the GPU through Orochi, which loads HIP's runtime when the program runs, so its
# host library builds with no ROCm. Its device code, its builders' kernels and Orochi's sort are
# left as sources. The build that links HIP RT's device code into its own kernels compiles all
# three with its own ROCm, since bitcode links only with code from the same compiler.
vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO GPUOpen-LibrariesAndSDKs/HIPRT
    REF 0629d08568fff39f9a36bf9ee800fc7bac5bb096
    SHA512 6bdb2e1d2f91dad8f9b16c59a91b5571536100a61ad3c0ec88f624820f3123db13e0ea06ee6a41b709d28bf483fa83e921e02f6ece921b374f5ad54e9d69c63e
    HEAD_REF main
    PATCHES
        # HIP RT moves a ray into a moving instance's space by the world's z where the instance's
        # own is meant, wherever a frame holds shear in its last column
        srt-inverse-shear.patch
        # hiprtSetHipRuntime() names the HIP runtime HIP RT loads, in place of its own search through
        # the environment and by name, which may find another than the one its caller runs on
        named-runtime.patch
)

# BITCODE has the library load its builders' kernels from code objects beside it, rather than
# compile them when it runs. Without ROCm the configure names the HIP SDK HIP_SDK_NOT_FOUND, and
# that name is part of the code objects' file names, which hiprt.h gives as HIP_VERSION_STR.
vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DFORCE_DISABLE_CUDA=ON
        -DBITCODE=ON
        -DGENERATE_BAKE_KERNEL=OFF
        -DBAKE_KERNEL=OFF
        -DBAKE_COMPILED_KERNEL=OFF
        -DPRECOMPILE=OFF
        -DHIPRTEW=OFF
        -DNO_UNITTEST=ON
)
vcpkg_cmake_install()

# HIP RT installs its whole library to bin, and its names carry its version.
file(STRINGS "${SOURCE_PATH}/version.txt" parts LIMIT_COUNT 2)
list(GET parts 0 major)
list(GET parts 1 minor)
math(EXPR number "${major} * 1000 + ${minor}")
string(LENGTH "${number}" length)
math(EXPR padding "5 - ${length}")
string(REPEAT "0" ${padding} zeroes)
set(HIPRT_NAME "hiprt${zeroes}${number}64")

foreach(prefix IN ITEMS "${CURRENT_PACKAGES_DIR}" "${CURRENT_PACKAGES_DIR}/debug")
    file(MAKE_DIRECTORY "${prefix}/lib")
    file(GLOB moved "${prefix}/bin/*.lib" "${prefix}/bin/*.so" "${prefix}/bin/*.so.*")
    foreach(file IN LISTS moved)
        get_filename_component(name "${file}" NAME)
        file(RENAME "${file}" "${prefix}/lib/${name}")
    endforeach()
    file(GLOB unused "${prefix}/bin/*.exp")
    if(unused)
        file(REMOVE ${unused})
    endif()
endforeach()
if(NOT VCPKG_TARGET_IS_WINDOWS)
    file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/bin" "${CURRENT_PACKAGES_DIR}/debug/bin")
endif()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")

configure_file("${CMAKE_CURRENT_LIST_DIR}/hiprt-config.cmake.in" "${CURRENT_PACKAGES_DIR}/share/${PORT}/hiprt-config.cmake" @ONLY)
include(CMakePackageConfigHelpers)
write_basic_package_version_file("${CURRENT_PACKAGES_DIR}/share/${PORT}/hiprt-config-version.cmake" VERSION "${VERSION}"
    COMPATIBILITY ExactVersion)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/license.txt")
