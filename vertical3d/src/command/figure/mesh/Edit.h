/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/flat/Move.h>
#include <api/brep/Index.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>

#include <vector>

#include <glm/vec2.hpp>

/*
 * Changes to the points and the fixed edges of a figure's mesh. A place is in the space of the
 * slot's joint, and a point is named by its number in the mesh, from 0.
 *
 * A point that stays keeps its weights and its blend shapes' offsets. A mesh linked to the one that
 * changes shows the change too.
 *
 * Each is refused for anything but a mesh with geometry of its own, and as the function of
 * brep::flat that it uses is.
 */
namespace v3d::editor::command::figure::mesh {

/**
 * Add points inside a mesh, which are then what is selected.
 **/
[[nodiscard]] Change::Made addPoints(const Change::Subject& subject, const std::vector<glm::vec2>& places);

/**
 * Add a point on an edge of a mesh, which is then what is selected. An outline or a fixed edge runs
 * through it.
 *
 * @param share how far along the edge the point is, above 0 and below 1, from the first of its ends
 **/
[[nodiscard]] Change::Made addPointOnEdge(const Change::Subject& subject, const scene::item::flat::outline::Ends& ends, float share);

/**
 * Move points of a mesh.
 *
 * @param imageStays whether the image stays where it is under the points, or else follows them
 **/
[[nodiscard]] Change::Made movePoints(const Change::Subject& subject, const std::vector<v3d::brep::flat::Move>& moves, bool imageStays);

/**
 * Remove points of a mesh, with the fixed edges that end at them. Nothing is selected after it.
 **/
[[nodiscard]] Change::Made removePoints(const Change::Subject& subject, const std::vector<v3d::brep::Index>& points);

/**
 * Fix edges between points of a mesh, so that no triangle crosses them.
 **/
[[nodiscard]] Change::Made fixEdges(const Change::Subject& subject, const std::vector<scene::item::flat::outline::Ends>& edges);

/**
 * Release fixed edges of a mesh. It is refused for two points that no fixed edge joins.
 **/
[[nodiscard]] Change::Made releaseEdges(const Change::Subject& subject, const std::vector<scene::item::flat::outline::Ends>& edges);

};  // namespace v3d::editor::command::figure::mesh
