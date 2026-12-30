/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <vector>

namespace v3d::brep::weight::internal {

/**
 * The points an edge joins to each of some points.
 *
 * @return a list for every vertex of the mesh, empty for one that is not among the points
 **/
std::vector<std::vector<Index>> neighbours(const BRep& mesh, const std::vector<Index>& points);

};  // namespace v3d::brep::weight::internal
