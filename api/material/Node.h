/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <map>
#include <string>

#include "Input.h"

namespace v3d::material {

/**
 * A node of a material's patterns: its MaterialX definition, such as ND_noise3d_color3, and the
 * inputs set on it. Its outputs are its definition's.
 **/
struct Node {
    std::string definition {};
    std::map<std::string, Input> inputs {};

    bool operator==(const Node&) const = default;
};

};  // namespace v3d::material
