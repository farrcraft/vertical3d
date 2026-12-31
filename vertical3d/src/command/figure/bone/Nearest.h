/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/Bones.h>

#include <cstddef>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure::bone {

/**
 * The bone of a 2D joint by its own length, along its x axis, whatever joints are beneath it.
 * @param length how far it runs
 * @param placed from the joint's space to the one the bone is given in
 **/
v3d::brep::weight::Bones::Segment along(float length, const glm::mat3& placed);

/**
 * Which bone a point is nearest to in a straight line.
 *
 * @param bones at least one, in the plane and the space of the point
 * @return its place in the list, and the first of those equally near
 **/
std::size_t nearest(const glm::vec2& point, const std::vector<v3d::brep::weight::Bones::Segment>& bones);

};  // namespace v3d::editor::command::figure::bone
