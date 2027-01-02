/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec2.hpp>

namespace v3d::editor::scene::image {

/**
 * A rectangle of a painting, in whole pixels. The origin is the canvas's top left corner, with y
 * running down. It can reach past the canvas on any side, as a layer's paint can.
 **/
struct Frame final {
    glm::ivec2 corner{ 0 };     /**< the first pixel, at the rectangle's top left **/
    glm::uvec2 size{ 1U };

    bool operator==(const Frame& other) const = default;
};

};  // namespace v3d::editor::scene::image
