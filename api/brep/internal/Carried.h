/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep::internal {

/**
 * What one copy of a vertex carries beside its position.
 **/
struct Carried {
    glm::vec3 normal{0.0F};
    glm::vec2 uv{0.0F};
    glm::vec4 color{0.0F};

    bool operator==(const Carried& other) const = default;
};

};  // namespace v3d::brep::internal
