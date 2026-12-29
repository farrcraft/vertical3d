/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstddef>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 * @return where each point of a geometry is, in the vertices' order
 **/
std::vector<glm::vec3> pointsOf(const v3d::brep::BRep& geometry);

/**
 * A copy of a geometry with its points moved.
 *
 * It has the same parts, attributes and slots, under the same numbers. It has none of the blend
 * shapes' targets and no held shape, which are measured from the points as they were. Each face
 * with a moved point takes the normal its points give. A corner's own normal is held relative to
 * the faces round it, so it follows them. A face squashed flat keeps the normal it had.
 *
 * @param points one for each vertex, in the vertices' order
 **/
boost::shared_ptr<const v3d::brep::BRep> moved(const v3d::brep::BRep& geometry, const std::vector<glm::vec3>& points);

/**
 * @return about how many bytes a geometry takes: its parts and the values of its attributes
 **/
std::size_t bytesOf(const v3d::brep::BRep& geometry);

};  // namespace v3d::editor::scene::deform
