/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>

#include <expected>

#include "Bound.h"
#include "Joints.h"
#include "Pictures.h"
#include "Points.h"

namespace v3d::editor::scene::exchange::cutout {

/**
 * A rig's mesh as geometry, with its UVs, a weight group for each joint it is bound to, and its
 * targets as the targets of blend shapes.
 *
 * Triangles that name a point twice, and points no triangle names, are left out. Geometry can have
 * one triangle on each side of an edge. A triangle that would be another on a side is turned over,
 * which shows the same, or else gets points of its own there.
 *
 * @param points the mesh's points
 * @param stretch what takes the mesh's UVs to those of the image it shows
 * @param split receives whether a triangle got points of its own
 * @return the geometry, or a failure that follows the mesh's name
 **/
[[nodiscard]] std::expected<Bound, v3d::type::Failure> meshOf(const v3d::animation::rig::attachment::Mesh& mesh, const Points& points, const Joints& joints,
    const Pictures::Stretch& stretch, bool* split);

/**
 * A polygon through some points, in their order.
 *
 * @return the geometry, or a failure that follows the attachment's name
 **/
[[nodiscard]] std::expected<Bound, v3d::type::Failure> polygonOf(const Points& points, const Joints& joints);

/**
 * A rig's path as a curve, whose handles are where the file has them.
 *
 * @param points the path's controls
 **/
item::flat::outline::Path pathOf(const v3d::animation::rig::attachment::Path& path, const Points& points, const Joints& joints);

};  // namespace v3d::editor::scene::exchange::cutout
