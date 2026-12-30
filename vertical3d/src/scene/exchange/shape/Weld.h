/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/interchange/Mesh.h>

#include <vector>

/**
 * The targets of a file's mesh made into blend shapes, and blend shapes put where a file plays
 * them.
 **/
namespace v3d::editor::scene::exchange::shape {

/**
 * Make one point of those a file's mesh has in one place that never part. Points that a target
 * moves apart, or that different joints move, such as those of two closed lips, stay apart.
 *
 * @param skinned whether the mesh wears a skin that fits it, so that its influences are read
 * @param polygons the mesh's polygons, which are given the points that are left. A build then has
 *        to leave them as they are
 * @return the point each of the mesh's became, or INVALID_ID for one no face names
 **/
std::vector<v3d::brep::Index> weld(const v3d::interchange::Mesh& source, bool skinned, v3d::brep::build::Polygons* polygons);

};  // namespace v3d::editor::scene::exchange::shape
