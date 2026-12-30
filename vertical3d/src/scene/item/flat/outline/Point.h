/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec2.hpp>

namespace v3d::editor::scene::item::flat::outline {

/**
 * A place and a direction on the slot's joint, where a game puts something, such as the end of a
 * barrel.
 **/
struct Point final {
    glm::vec2 translation{ 0.0F };  /**< in the joint's space **/
    float rotation = 0.0F;          /**< in degrees, counter-clockwise from the joint's x axis **/

    bool operator==(const Point& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat::outline
