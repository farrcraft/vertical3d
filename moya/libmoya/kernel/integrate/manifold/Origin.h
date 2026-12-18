/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate::manifold {

/**
 * The shading point a walk starts from: where it lies, where a ray leaving on its geometric
 * normal's side starts from, its geometric normal and its shading normal. A path keeps this point
 * so that a walk run later starts from it exactly as one run there.
 **/
struct Origin {
    glm::vec3 position { 0.0F };
    glm::vec3 leave { 0.0F };
    glm::vec3 geometric { 0.0F, 0.0F, 1.0F };
    glm::vec3 normal { 0.0F, 0.0F, 1.0F };
};

};  // namespace v3d::moya::kernel::integrate::manifold
