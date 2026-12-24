/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/Executable.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elifdef __APPLE__
#include <mach-o/dyld.h>
#else
#include <limits.h>
#include <unistd.h>
#endif

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::moya {

namespace {

/**
 * The directory a host placed moya's run-time files in, or nothing, once the directory given, if
 * any, is placed.
 **/
std::optional<boost::filesystem::path> placement(const std::optional<boost::filesystem::path> & place) {
    static std::mutex placing;  // process-wide: guards placed
    static std::optional<boost::filesystem::path> placed;  // process-wide: a process loads each run-time file once, from where its host placed them
    const std::lock_guard lock(placing);
    if (place) {
        placed = place;
    }
    return placed;
}

};  // namespace

boost::filesystem::path executableDirectory() {
#ifdef _WIN32
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            throw std::runtime_error("the running executable's path cannot be found");
        }
        if (length < buffer.size()) {
            return boost::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#elifdef __APPLE__
    // the first call gives the size the path takes, with its closing zero
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size);
    if (size == 0 || _NSGetExecutablePath(buffer.data(), &size) != 0) {
        throw std::runtime_error("the running executable's path cannot be found");
    }
    // the path is the one the executable was started by, which may be a link to it
    boost::system::error_code error;
    const boost::filesystem::path executable = boost::filesystem::canonical(buffer.data(), error);
    if (error) {
        throw std::runtime_error("the running executable's path cannot be found: " + error.message());
    }
    return executable.parent_path();
#else
    std::vector<char> buffer(PATH_MAX);
    const ssize_t length = readlink("/proc/self/exe", buffer.data(), buffer.size());
    if (length <= 0 || static_cast<std::size_t>(length) >= buffer.size()) {
        throw std::runtime_error("the running executable's path cannot be found");
    }
    return boost::filesystem::path(std::string(buffer.data(), static_cast<std::size_t>(length))).parent_path();
#endif
}

boost::filesystem::path runtimeDirectory() {
    if (const std::optional<boost::filesystem::path> placed = placement(std::nullopt)) {
        return *placed;
    }
    return executableDirectory();
}

void placeRuntime(const boost::filesystem::path & directory) {
    placement(directory);
}

};  // namespace v3d::moya
