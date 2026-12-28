/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::moya {

/**
 * Ends the process at once with an exit code, after writing out what the standard streams hold.
 * No static object is destroyed and no function registered with atexit runs, in the program or in
 * a library it loaded.
 *
 * Windows ends every other thread before it destroys the libraries' static objects. A library
 * whose static object waits for one of those threads then waits for ever, as OpenUSD's do when
 * oneTBB's workers still held some of its work.
 *
 * The caller has closed its files and destroyed what it made. A Linux build under
 * AddressSanitizer checks for leaks first. When it finds one, it ends with the
 * sanitizer's exit code.
 *
 * @param status the process's exit code
 **/
[[noreturn]] void endProcess(int status);

};  // namespace v3d::moya
