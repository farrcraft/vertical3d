/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

/** One corner of a triangle: its point, its normal and its UVs, with v running up. **/
struct Corner {
    glm::vec3 point { 0.0F };
    glm::vec3 normal { 0.0F };
    glm::vec2 uv { 0.0F };
};

/**
 * The tangent of each corner of some triangles, along its UVs' u and square to its normal, with the
 * side its bitangent is on as w. Corners alike in point, normal, UVs and side share one, which
 * weighs each of their triangles by its angle. A triangle whose UVs have no area gives none, and a
 * corner of no other has any direction square to its normal.
 *
 * @param corners three to a triangle
 **/
std::vector<glm::vec4> tangentsOf(const std::vector<Corner>& corners);

};  // namespace v3d::interchange::gltf::internal
