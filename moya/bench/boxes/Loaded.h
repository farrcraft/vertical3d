/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Module.h>

#include <string>

namespace v3d::moya::bench::boxes {

/** A library named on the command line, and its table of entry points. **/
struct Loaded {
    std::string name;
    const device::cpu::Module * module { nullptr };
};

};  // namespace v3d::moya::bench::boxes
