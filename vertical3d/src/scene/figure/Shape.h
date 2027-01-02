/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>

#include <cstdint>
#include <expected>
#include <vector>

#include "Places.h"

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::figure {

/**
 * The joint of the slot an attachment is in.
 **/
struct Standing final {
    std::int64_t joint = 0;     /**< its document id **/
    glm::mat3 setup{ 1.0F };    /**< from its space to the rig's, in the setup pose **/
};

/**
 * A mesh's points, UVs and triangles in the engine's form, with no images and no colour yet.
 *
 * The triangles are those of each face in turn, so a later face is drawn over an earlier one. A
 * point whose corners have different UVs becomes one point for each. The points are in the order of
 * the geometry's vertices, and a vertex that no face uses is left out. The engine's v runs down the
 * image.
 *
 * Without binds the points are in the rig's space, where they stand in the setup pose, and have no
 * influences. With binds, the weights of a point in the groups that are bound are scaled to sum to
 * one. A point in none of these is given wholly to the slot's joint, and stays where that joint
 * puts it.
 *
 * @param mesh a mesh that passes Mesh::check()
 * @param joints the place of each of the rig's joints
 * @return the shape, or a failure that follows the mesh's name when it is bound to a joint the rig
 *         does not have
 **/
[[nodiscard]] std::expected<v3d::animation::rig::attachment::Mesh, v3d::type::Failure> shapeOf(const item::flat::Mesh& mesh, const Standing& standing,
    const Places& joints);

/**
 * @return the vertex of a geometry that each point of the engine's mesh is of, as shapeOf() orders
 *         them. A vertex has a point for each of its UVs, and none when no face uses it
 **/
std::vector<v3d::brep::Index> vertexOfEach(const v3d::brep::BRep& mesh);

/**
 * A polygon's points in the engine's form, in their order round it, placed and weighted as
 * shapeOf() does a mesh's.
 *
 * @param geometry one that outline::checkPolygon() accepts with the binds
 **/
[[nodiscard]] std::expected<v3d::animation::rig::attachment::Vertices, v3d::type::Failure> polygonOf(const v3d::brep::BRep& geometry,
    const std::vector<item::flat::Mesh::Bind>& binds, const Standing& standing, const Places& joints);

/**
 * A path's controls in the engine's form, placed and weighted as shapeOf() does a mesh's points:
 * the left handle, the point and the right handle of each point in turn.
 *
 * @param path one that Path::check() accepts
 **/
[[nodiscard]] std::expected<v3d::animation::rig::attachment::Vertices, v3d::type::Failure> controlsOf(const item::flat::outline::Path& path,
    const Standing& standing, const Places& joints);

/**
 * How long each curve between two points of a path is in the setup pose.
 *
 * @param path the path the controls are of
 * @param controls what controlsOf() gave
 * @param setup from the space of each of the rig's joints to the rig's, in the setup pose
 **/
std::vector<float> lengthsOf(const item::flat::outline::Path& path, const v3d::animation::rig::attachment::Vertices& controls, const std::vector<glm::mat3>& setup);

};  // namespace v3d::editor::scene::figure
