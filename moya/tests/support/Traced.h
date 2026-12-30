/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdlib>
#include <string>

namespace v3d::moya::tracing {

/**
 * Has OpenUSD trace every program started while this lives. OpenUSD's trace library prints its
 * report to stdout from a function it registers with atexit, so a program that prints the report
 * ran the teardown of its libraries.
 **/
class Traced {
 public:
    Traced() {
        set("1");
    }

    Traced(const Traced &) = delete;
    Traced & operator=(const Traced &) = delete;
    Traced(Traced &&) = delete;
    Traced & operator=(Traced &&) = delete;

    ~Traced() {
        set("0");
    }

    /** Whether what a program printed holds the trace's report. **/
    static bool reported(const std::string & printed) {
        return printed.find("Tree view  ====") != std::string::npos;
    }

 private:
    static void set(const char * value) {
#ifdef _WIN32
        static_cast<void>(_putenv_s("PXR_ENABLE_GLOBAL_TRACE", value));
#else
        static_cast<void>(setenv("PXR_ENABLE_GLOBAL_TRACE", value, 1));
#endif
    }
};

};  // namespace v3d::moya::tracing
