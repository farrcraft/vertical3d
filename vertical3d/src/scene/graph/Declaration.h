/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include "Input.h"
#include "Name.h"

namespace v3d::editor::scene::graph {

/**
 * What a node makes and everything it makes it from.
 **/
struct Declaration final {
    Name output;                    /**< the one value the node makes **/
    std::vector<Input> inputs{};    /**< the values it reads, which it finds by their place in this list **/
    bool frame = false;             /**< whether it reads the number of the frame **/
};

};  // namespace v3d::editor::scene::graph
