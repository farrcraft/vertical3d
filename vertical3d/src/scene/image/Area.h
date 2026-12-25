/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec2.hpp>

namespace v3d::editor::scene::image {

/**
 * A rectangle of an image file, in whole pixels. The origin is the image's top left corner, with y
 * running down.
 **/
struct Area final {
    glm::uvec2 corner{ 0U };    /**< the first pixel, at the rectangle's top left **/
    glm::uvec2 size{ 1U };

    bool operator==(const Area& other) const = default;
};

};  // namespace v3d::editor::scene::image
