/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec2.hpp>

namespace v3d::animation::rig::attachment {

/**
 * A place and a direction, such as where an effect starts. It is not drawn.
 **/
struct Point final {
    glm::vec2 translation{ 0.0F };  /**< in the joint's space **/
    float rotation{ 0.0F };
};

};  // namespace v3d::animation::rig::attachment
