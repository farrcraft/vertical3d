/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Ending.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <iostream>

// GCC defines a macro under AddressSanitizer, and Clang has a feature test
#ifdef __linux__
#ifdef __SANITIZE_ADDRESS__
#define V3D_MOYA_LEAK_CHECK
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define V3D_MOYA_LEAK_CHECK
#endif
#endif
#endif

#ifdef V3D_MOYA_LEAK_CHECK
#include <sanitizer/lsan_interface.h>
#endif

namespace v3d::moya {

void endProcess(int status) {
    std::cout.flush();
    std::cerr.flush();
    std::clog.flush();
    std::fflush(nullptr);
#ifdef V3D_MOYA_LEAK_CHECK
    // the sanitizer otherwise checks from a function registered with atexit, which does not run.
    // Its report goes to stderr, after all that the program printed
    __lsan_do_leak_check();
#endif
#ifdef _WIN32
    // _Exit would not do: it leaves out the program's own static objects, but calls ExitProcess,
    // which still destroys those of every library
    ::TerminateProcess(::GetCurrentProcess(), static_cast<UINT>(status));
#endif
    std::_Exit(status);
}

};  // namespace v3d::moya
