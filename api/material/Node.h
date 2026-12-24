/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <map>
#include <optional>
#include <string>

#include "Input.h"

#include <glm/vec2.hpp>

namespace v3d::material {

/**
 * A node of a material's patterns: its MaterialX definition, such as ND_noise3d_color3, and the
 * inputs set on it. Its outputs are its definition's.
 *
 * position is where a graph of the material shows the node, by its top left corner, with y running
 * down. One is about the size of a node, as MaterialX and USD measure it. A node with none is
 * placed by whatever shows the graph. It changes nothing of how the material looks.
 **/
struct Node {
    std::string definition {};
    std::map<std::string, Input> inputs {};
    std::optional<glm::vec2> position {};

    bool operator==(const Node&) const = default;
};

};  // namespace v3d::material
