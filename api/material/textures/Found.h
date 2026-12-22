/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/textures/Set.h>

#include <string>
#include <vector>

namespace v3d::material::textures {

/**
 * The texture sets of a folder, in the order of their names, and a note of each image that is in
 * none of them.
 **/
struct Found {
    std::vector<Set> sets {};
    std::vector<std::string> notes {};
};

};  // namespace v3d::material::textures
