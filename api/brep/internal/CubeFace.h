/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::internal {

/**
 * One face of the cube, and where it lies in the cross its texture unfolds into.
 *
 * Seen from outside, right runs to the right of the face and up to its top. corner is the
 * bottom left of the face's square in the cross.
 **/
struct CubeFace {
    std::vector<glm::vec3> points;
    glm::vec3 right{0.0F};
    glm::vec3 up{0.0F};
    glm::vec2 corner{0.0F};
};

};  // namespace v3d::brep::internal
