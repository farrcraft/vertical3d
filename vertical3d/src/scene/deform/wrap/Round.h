/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <vector>

#include "Binding.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 * How a surface turns and stretches round one of its vertices, from the bind to now.
 **/
struct Round final {
    glm::dquat turn{ 1.0, 0.0, 0.0, 0.0 };
    glm::dmat3 stretch{ 1.0 };
    bool still = true;      /**< whether the vertex and the corners at it are where they were **/
};

/**
 * How a surface turns round each vertex that a point of the bound mesh has a place by. The rest are
 * not worked out.
 *
 * @param surface the mesh that is followed, which the binding fits
 * @param now where each of its vertices is, in the bound mesh's space
 * @param mirrored whether the surface is mirrored from what it was at the bind
 * @return one for each vertex of the surface
 **/
std::vector<Round> roundsOf(const Binding& binding, const v3d::brep::BRep& surface, const std::vector<glm::vec3>& now, bool mirrored);

};  // namespace v3d::editor::scene::deform::wrap
