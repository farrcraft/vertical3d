/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/ext/quaternion_double.hpp>
#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::deform {

/**
 * One joint's motion as a dual quaternion, and the stretch that comes before it.
 **/
struct Motion final {
    glm::dquat real;
    glm::dquat dual;
    glm::dmat3 stretch;
};

};  // namespace v3d::editor::scene::deform
