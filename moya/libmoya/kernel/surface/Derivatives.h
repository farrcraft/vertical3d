/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::surface {

/**
 * How a shading point's position and shading normal change as the point moves across its surface,
 * in world space. The point moves along two directions of unit length at right angles, in the
 * plane the geometric normal faces. Each change of the normal is for a step of unit length, and
 * lies in the plane the shading normal faces, since the normal keeps its length.
 **/
struct Derivatives {
    /** The two directions the point moves along. **/
    glm::vec3 alongU { 1.0F, 0.0F, 0.0F };
    glm::vec3 alongV { 0.0F, 1.0F, 0.0F };

    /** How the shading normal changes along each. **/
    glm::vec3 normalU { 0.0F };
    glm::vec3 normalV { 0.0F };
};

};  // namespace v3d::moya::kernel::surface
