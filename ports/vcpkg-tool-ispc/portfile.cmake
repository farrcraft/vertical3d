# ISPC builds with its own LLVM, so the port installs the compiler its release builds rather than
# building it. The compiler runs on the host and ships in nothing it compiles.
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
set(VCPKG_POLICY_SKIP_ARCHITECTURE_CHECK enabled)
set(VCPKG_BUILD_TYPE release)

# vcpkg would add a run path to the installed programs and libraries. On macOS that breaks the
# signature the release carries, and macOS then kills the compiler as it starts. The compiler links
# only the system's libraries, so it needs no run path on Linux or macOS.
set(VCPKG_FIXUP_MACHO_RPATH OFF)
set(VCPKG_FIXUP_ELF_RPATH OFF)

if(VCPKG_TARGET_IS_WINDOWS)
    set(archive "ispc-v${VERSION}-windows.zip")
    set(sha512 732fb5702cc8f2d77975a87b21ef697384d9b7d49f75086b3a89fdf39f155584340719012e3721e42d8cb5945b8b85bfea6b182a7afbc701a1af6e7e9b85d980)
    set(folder "ispc-v${VERSION}-windows")
elseif(VCPKG_TARGET_IS_LINUX AND VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
    set(archive "ispc-v${VERSION}-linux.aarch64.tar.gz")
    set(sha512 85892e88677e89399ef6104bf0d7395a97ee918f42d42f793ba834d78f07a49167cc79135513f7745b0c766698040f5a4c27ff6a12cefe2e7276d369603ae070)
    set(folder "ispc-v${VERSION}-linux.aarch64")
elseif(VCPKG_TARGET_IS_LINUX)
    set(archive "ispc-v${VERSION}-linux.tar.gz")
    set(sha512 b99db7514971795673b707b4647813230f9b90f12b6f3f2f4cd9339c450a6d76433ef436a70487094d7deb77e8e5f6fa3be8b759ed5d2da38441a421b4f4d3fa)
    set(folder "ispc-v${VERSION}-linux")
elseif(VCPKG_TARGET_IS_OSX)
    set(archive "ispc-v${VERSION}-macOS.arm64.tar.gz")
    set(sha512 72a8570db8de427589e9348a8f4b4ed5bed200143624354ed87904ae366c1bb9262409af96d55d02de99290e8860d7961f6c587ca24cb94c79a2c1edd57068a3)
    set(folder "ispc-v${VERSION}-macOS.arm64")
else()
    message(FATAL_ERROR "ISPC's releases are taken only for Windows on x64, Linux on x64 and arm64, and macOS on arm64")
endif()

vcpkg_download_distfile(archive_path
    URLS "https://github.com/ispc/ispc/releases/download/v${VERSION}/${archive}"
    FILENAME "${archive}"
    SHA512 ${sha512}
)

set(release "${CURRENT_BUILDTREES_DIR}/release")
file(REMOVE_RECURSE "${release}")
vcpkg_extract_archive(ARCHIVE "${archive_path}" DESTINATION "${release}")
# The compiler finds its standard headers in ../include, and on Linux its libraries in ../lib, so
# the release's layout is kept. Each file keeps its permissions, so the compiler stays executable
foreach(part IN ITEMS bin include lib)
    file(INSTALL "${release}/${folder}/${part}" DESTINATION "${CURRENT_PACKAGES_DIR}/tools/${PORT}" USE_SOURCE_PERMISSIONS)
endforeach()

# A compiler that does not start fails here, rather than in a port that compiles with it. With the
# run paths left alone, vcpkg changes no file after this, so what runs here is what is installed.
vcpkg_execute_required_process(
    COMMAND "${CURRENT_PACKAGES_DIR}/tools/${PORT}/bin/ispc${VCPKG_HOST_EXECUTABLE_SUFFIX}" --version
    WORKING_DIRECTORY "${CURRENT_PACKAGES_DIR}"
    LOGNAME "version-${TARGET_TRIPLET}"
)

vcpkg_install_copyright(FILE_LIST "${release}/${folder}/LICENSE.txt")
