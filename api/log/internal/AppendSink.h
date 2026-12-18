/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <spdlog/sinks/base_sink.h>

#include <cstddef>
#include <mutex>
#include <string>

namespace v3d::log::internal {

/**
 * A sink that adds each line to the end of a file in one write, which the system makes an
 * append. Several processes may write one file at once, and none overwrites another's line.
 *
 * spdlog's own file sink writes through the C runtime, whose append mode on Windows moves to the
 * end of the file and then writes, as two steps. Two processes that take the first step at once
 * write at the same place. This sink opens the file for appending alone instead: on Windows with
 * FILE_APPEND_DATA and no other right to write, and elsewhere with O_APPEND.
 *
 * Each line is written when it is logged, so flushing writes nothing.
 **/
class AppendSink final : public spdlog::sinks::base_sink<std::mutex> {
 public:
    /**
     * Opens the file, making it when it does not exist. Its directory has to exist.
     *
     * @param path the file, as UTF-8
     * @throws spdlog::spdlog_ex when the file cannot be opened, naming it and the system's reason
     **/
    explicit AppendSink(const std::string& path);
    ~AppendSink() override;
    AppendSink(const AppendSink&) = delete;
    AppendSink& operator=(const AppendSink&) = delete;
    AppendSink(AppendSink&&) = delete;
    AppendSink& operator=(AppendSink&&) = delete;

 protected:
    void sink_it_(const spdlog::details::log_msg& message) override;
    void flush_() override;

 private:
    /** Writes the bytes to the end of the file in one write. **/
    void append(const char* bytes, std::size_t size);

    /** The file, as UTF-8, which a failure names. **/
    std::string path_;
#ifdef _WIN32
    void* handle_ { nullptr };
#else
    int descriptor_ { -1 };
#endif
};

};  // namespace v3d::log::internal
