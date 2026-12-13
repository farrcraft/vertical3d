/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "AppendSink.h"

#include <spdlog/common.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#endif

#include <cstddef>
#include <string>
#include <system_error>

namespace v3d::log::internal {

namespace {

/** The error spdlog throws for a file it cannot open or write, naming the file and the reason. **/
spdlog::spdlog_ex failure(const std::string& what, const std::string& path, int code) {
    return spdlog::spdlog_ex(what + " " + path + ": " + std::system_category().message(code));
}

#ifdef _WIN32
/** The path as Windows' wide characters, from UTF-8. **/
std::wstring widened(const std::string& path) {
    if (path.empty()) {
        return {};
    }
    const int size = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()), nullptr, 0);
    if (size <= 0) {
        throw failure("cannot read the name of the log", path, static_cast<int>(::GetLastError()));
    }
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()), wide.data(), size);
    return wide;
}
#endif

};  // namespace

/**
 **/
AppendSink::AppendSink(const std::string& path) : path_(path) {
#ifdef _WIN32
    // FILE_APPEND_DATA without FILE_WRITE_DATA makes every write an append at the end of the file
    HANDLE handle = ::CreateFileW(widened(path).c_str(), FILE_APPEND_DATA | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        throw failure("cannot open the log", path, static_cast<int>(::GetLastError()));
    }
    handle_ = handle;
#else
    descriptor_ = ::open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (descriptor_ < 0) {
        throw failure("cannot open the log", path, errno);
    }
#endif
}

/**
 **/
AppendSink::~AppendSink() {
#ifdef _WIN32
    ::CloseHandle(handle_);
#else
    ::close(descriptor_);
#endif
}

/**
 **/
void AppendSink::sink_it_(const spdlog::details::log_msg& message) {
    spdlog::memory_buf_t line;
    formatter_->format(message, line);
    append(line.data(), line.size());
}

/**
 **/
void AppendSink::flush_() {
}

/**
 **/
void AppendSink::append(const char* bytes, std::size_t size) {
#ifdef _WIN32
    DWORD written = 0;
    if (::WriteFile(handle_, bytes, static_cast<DWORD>(size), &written, nullptr) == FALSE || written != size) {
        throw failure("cannot write to the log", path_, static_cast<int>(::GetLastError()));
    }
#else
    ssize_t written = -1;
    do {
        written = ::write(descriptor_, bytes, size);
    } while (written < 0 && errno == EINTR);
    if (written < 0 || static_cast<std::size_t>(written) != size) {
        throw failure("cannot write to the log", path_, errno);
    }
#endif
}

};  // namespace v3d::log::internal
