/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::moya::bench {

/** The files of the OSL room's two shaders, each an .osl source or the .oso it compiles to. **/
struct OslShaders {
    std::string pattern;
    std::string surface;
};

};  // namespace v3d::moya::bench
