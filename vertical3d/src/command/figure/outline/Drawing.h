/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::command::figure::outline {

/**
 * The points of a clip, a bounding box or a path, in the space of the slot's joint.
 **/
struct Drawing final {
    std::vector<glm::vec2> points{};

    /**
     * The left and the right handle of each point of a path in turn. Without them a path is smooth
     * through its points.
     **/
    std::vector<glm::vec2> handles{};
};

};  // namespace v3d::editor::command::figure::outline
