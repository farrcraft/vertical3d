vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO AcademySoftwareFoundation/OpenShadingLanguage
    REF "v${VERSION}"
    SHA512 a479d189ba7e2194c7a698b95f7b277cee8ffc58d5ec5e53018d8af7e354ada108deb1daa2c7f43075a5d25a69ff58813f0db5f6cbf34dc54f8897ad616b6e0d
    HEAD_REF main
    PATCHES
        # Built without a texture system of its own, OSL stops a Debug build at the first group it
        # optimises, since the optimiser holds services made with no texture system. The patch
        # gives them the shading system's.
        optimizer-texture-system.patch
)

# winflexbison on Windows, the system's flex and bison elsewhere
vcpkg_find_acquire_program(FLEX)
vcpkg_find_acquire_program(BISON)

# LLVM is static, and OSL links it into its own libraries, so each configuration has to link
# LLVM's libraries of the same configuration. OSL finds them through llvm-config, and vcpkg
# installs one for each configuration.
set(llvm_config_release "${CURRENT_INSTALLED_DIR}/tools/llvm/llvm-config${VCPKG_HOST_EXECUTABLE_SUFFIX}")
set(llvm_config_debug "${CURRENT_INSTALLED_DIR}/debug/tools/llvm/llvm-config${VCPKG_HOST_EXECUTABLE_SUFFIX}")
if(NOT EXISTS "${llvm_config_debug}")
    set(llvm_config_debug "${llvm_config_release}")
endif()

# oslc compiles OSL's standard shaders while building, and runs only with OpenImageIO's and
# Imath's DLLs on its path. The shaders are the same in either configuration, so the Release build
# compiles and installs them, with the Release DLLs on the path. A Debug oslc would load those and
# fail on the mix of runtimes.
set(release_options -DOSL_BUILD_SHADERS=ON "-DLLVM_CONFIG=${llvm_config_release}")
set(debug_options -DOSL_BUILD_SHADERS=OFF "-DLLVM_CONFIG=${llvm_config_debug}")

set(batched "")
if("batched" IN_LIST FEATURES)
    set(batched "b8_AVX2,b8_AVX2_noFMA,b16_AVX512")
endif()

# OSL compiles its operations to LLVM bitcode, which it inlines into every group it compiles, on
# every platform, as OptiX needs. The bitcode is compiled by LLVM's own clang++ and tools, which
# vcpkg keeps among its tools and not under LLVM's prefix, where OSL looks for them. Python runs
# OSL's scripts that embed the bitcode, and the PTX, in its libraries.
set(llvm_tools "${CURRENT_INSTALLED_DIR}/tools/llvm")
vcpkg_find_acquire_program(PYTHON3)
# On macOS, LLVM's clang++ finds the C++ headers only in the SDK that -isysroot names, and OSL
# passes it only when CMAKE_OSX_SYSROOT is set, which vcpkg leaves empty. Apple's compilers find
# the SDK without it.
set(sysroot_options "")
if(VCPKG_TARGET_IS_OSX)
    execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
        OUTPUT_VARIABLE sdk OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE sdk_result)
    if(NOT sdk_result EQUAL 0 OR sdk STREQUAL "")
        message(FATAL_ERROR "xcrun found no macOS SDK, which LLVM's clang++ needs to compile OSL's bitcode")
    endif()
    set(sysroot_options "-DCMAKE_OSX_SYSROOT=${sdk}")
endif()
set(bitcode_options
    -DUSE_LLVM_BITCODE=ON
    "-DLLVM_BC_GENERATOR=${llvm_tools}/clang++${VCPKG_HOST_EXECUTABLE_SUFFIX}"
    "-DLLVM_AS_TOOL=${llvm_tools}/llvm-as${VCPKG_HOST_EXECUTABLE_SUFFIX}"
    "-DLLVM_LINK_TOOL=${llvm_tools}/llvm-link${VCPKG_HOST_EXECUTABLE_SUFFIX}"
    "-DLLVM_LLC_TOOL=${llvm_tools}/llc${VCPKG_HOST_EXECUTABLE_SUFFIX}"
    "-DLLVM_OPT_TOOL=${llvm_tools}/opt${VCPKG_HOST_EXECUTABLE_SUFFIX}"
    "-DPython3_EXECUTABLE=${PYTHON3}"
    # With Python found, OSL picks nanobind for bindings it does not build, and then requires
    # Python's development files. pybind11 is looked for only when the bindings are built.
    -DOSL_PYTHON_BINDINGS_BACKEND=pybind11
)
# OSL reads its bitcode lazily, erases what a group does not use, and then reads the rest. LLVM
# 23's reader then gives a GUID to a value at the address of one erased, which stops a Debug LLVM.
# Read whole, the bitcode is never read again after an erase.
string(APPEND VCPKG_CXX_FLAGS " -DOSL_FORCE_BITCODE_PARSE")
string(APPEND VCPKG_C_FLAGS " -DOSL_FORCE_BITCODE_PARSE")

# OSL's PTX library is compiled by nvcc, from the CUDA toolkit the build that asks for the
# feature names in V3D_CUDA_PATH, passed through VCPKG_KEEP_ENV_VARS and not tracked by vcpkg.
set(optix_options -DOSL_USE_OPTIX=OFF)
if("optix" IN_LIST FEATURES)
    if("$ENV{V3D_CUDA_PATH}" STREQUAL "")
        message(FATAL_ERROR "openshadinglanguage[optix] compiles OSL's PTX with the CUDA toolkit the V3D_CUDA_PATH environment variable names, and it is not set")
    endif()
    file(TO_CMAKE_PATH "$ENV{V3D_CUDA_PATH}" cuda)
    if(NOT EXISTS "${cuda}/bin/nvcc${VCPKG_HOST_EXECUTABLE_SUFFIX}")
        message(FATAL_ERROR "openshadinglanguage[optix] finds no nvcc in the CUDA toolkit at ${cuda}")
    endif()
    # nvcc's front end rejects fmt's headers unless fmt is told the source is not UTF-8
    set(optix_options
        -DOSL_USE_OPTIX=ON
        "-DCUDAToolkit_ROOT=${cuda}"
        "-DOPTIX_INCLUDE_DIR=${CURRENT_INSTALLED_DIR}/include/optix"
        -DOSL_EXTRA_NVCC_ARGS=-DFMT_UNICODE=0
    )
endif()

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DOSL_BUILD_TESTS=OFF
        -DBUILD_TESTING=OFF
        -DOSL_BUILD_PLUGINS=OFF
        -DINSTALL_DOCS=OFF
        -DUSE_PYTHON=OFF
        -DUSE_QT=OFF
        -DOSL_NO_DEFAULT_TEXTURESYSTEM=ON
        -DBUILD_MISSING_ROBINMAP=OFF
        -DCMAKE_DISABLE_FIND_PACKAGE_partio=ON
        "-DUSE_BATCHED=${batched}"
        ${bitcode_options}
        ${optix_options}
        ${sysroot_options}
        "-DFLEX_EXECUTABLE=${FLEX}"
        "-DBISON_EXECUTABLE=${BISON}"
    OPTIONS_RELEASE
        ${release_options}
    OPTIONS_DEBUG
        ${debug_options}
)
if(VCPKG_TARGET_IS_WINDOWS)
    vcpkg_add_to_path(PREPEND "${CURRENT_INSTALLED_DIR}/bin")
endif()
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH "lib/cmake/OSL" PACKAGE_NAME OSL)

# OSLConfig.cmake finds the prefix three directories above itself, where OSL installs it. vcpkg
# moves it to share/OSL, two directories below the prefix.
vcpkg_replace_string("${CURRENT_PACKAGES_DIR}/share/OSL/OSLConfig.cmake"
    [[get_filename_component(_IMPORT_PREFIX "${CMAKE_CURRENT_LIST_DIR}/../../../" ABSOLUTE)]]
    [[get_filename_component(_IMPORT_PREFIX "${CMAKE_CURRENT_LIST_DIR}/../../" ABSOLUTE)]]
)

# oslversion.h names where the shaders were installed, which is vcpkg's directory of the package
# while it is built. The header gives the path below the prefix, so no machine's path is in it.
vcpkg_replace_string("${CURRENT_PACKAGES_DIR}/include/OSL/oslversion.h"
    "\"${CURRENT_PACKAGES_DIR}/share/OSL/shaders\""
    "\"share/OSL/shaders\""
)

vcpkg_copy_tools(TOOL_NAMES oslc oslinfo AUTO_CLEAN)

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.md" "${SOURCE_PATH}/THIRD-PARTY.md")
