# OptiX's headers, at a pinned tag of NVIDIA's own repository of them. OptiX's implementation is
# in NVIDIA's driver, which a program loads when it runs, so the port builds nothing. NVIDIA's
# licence allows the headers to be distributed in binary form only, so they are fetched here and
# never committed to the tree.
set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_PACKAGE enabled)

# v9.1.0
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO NVIDIA/optix-dev
    REF f1f6dd803f3159992d248178f6e09421c6eb8b6d
    SHA512 54f98235206d0156552f8004438c072e0796c16d75a2cb9abc0367ce5d00b281d2ec34173316bf8c34e81e302bc0042f1dcbe3d17ac7a0ee980a14493991d7a1
    HEAD_REF main
)

# Under a directory of their own, so that a target sees them only when it links optix::headers.
file(INSTALL "${SOURCE_PATH}/include/" DESTINATION "${CURRENT_PACKAGES_DIR}/include/optix")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/optix-config.cmake" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.txt")
