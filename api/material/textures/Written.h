/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures {

/** The files a texture set was written as, and a note of each input of the material's it lacks. **/
struct Written {
    std::vector<boost::filesystem::path> files {};
    std::vector<std::string> notes {};
};

};  // namespace v3d::material::textures
