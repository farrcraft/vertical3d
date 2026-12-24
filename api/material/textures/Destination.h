/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures {

/** Where a texture set is written, and the name its files give the set. **/
struct Destination {
    boost::filesystem::path directory {};
    std::string set {};
};

};  // namespace v3d::material::textures
