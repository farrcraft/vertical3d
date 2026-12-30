/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Logger.h"

#include <spdlog/sinks/stdout_sinks.h>

#include <memory>
#include <mutex>
#include <string>

#include "internal/AppendSink.h"

namespace v3d::log {

namespace {

/**
 * Held while the log is looked up and made, so that two threads making the first Logger at once
 * make one log, and the second does not register the name again.
 **/
std::mutex& making() {
    static std::mutex held;  // process-wide: spdlog's registry of loggers is one for the process
    return held;
}

};  // namespace

/**
 **/
bool Logger::open(const std::string& path) {
    const std::scoped_lock lock(making());
    // spdlog throws when a name is registered twice, so drop the current log first
    if (spdlog::get(NAME)) {
        spdlog::drop(NAME);
    }
    bool opened = false;
    create(path, &opened);
    return opened;
}

/**
 **/
Logger::Logger() {
    const std::scoped_lock lock(making());
    logger_ = spdlog::get(NAME);
    if (!logger_) {
        bool opened = false;
        logger_ = create(DEFAULT_PATH, &opened);
    }
}

/**
 **/
std::shared_ptr<spdlog::logger> Logger::get() const {
    return logger_;
}

std::shared_ptr<spdlog::logger> Logger::create(const std::string& path, bool* opened) {
    std::shared_ptr<spdlog::logger> logger;
    std::string why;
    try {
        logger = std::make_shared<spdlog::logger>(NAME, std::make_shared<internal::AppendSink>(path));
        spdlog::register_logger(logger);
    } catch (const spdlog::spdlog_ex& error) {
        why = error.what();
        logger = spdlog::stderr_logger_mt(NAME);
    }
    *opened = why.empty();
    if (!*opened) {
        logger->warn("could not open the log file {}, logging to stderr instead: {}", path, why);
    }
    logger->set_level(spdlog::level::debug);
    // the file sink writes each line as it is logged. stderr's sink flushes at info and above, so
    // that an app that hangs rather than returning from main keeps its last lines there too
    logger->flush_on(spdlog::level::info);
    return logger;
}

};  // namespace v3d::log
