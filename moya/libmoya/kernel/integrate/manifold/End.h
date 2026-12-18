/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate::manifold {

/**
 * Where a walk ends: a point, or for a light that lies afar the unit direction towards it.
 **/
struct End {
    glm::vec3 point { 0.0F };
    bool afar { false };
};

};  // namespace v3d::moya::kernel::integrate::manifold
