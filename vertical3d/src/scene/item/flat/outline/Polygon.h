/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <expected>
#include <vector>

/**
 * What a slot can show that has no image: a clip, a bounding box, a point and a path. A view draws
 * each as lines.
 **/
namespace v3d::editor::scene::item::flat::outline {

/**
 * The vertices of a polygon, in their order round it from the first vertex.
 *
 * @param geometry a geometry whose first face is the polygon
 **/
std::vector<v3d::brep::Index> loopOf(const v3d::brep::BRep& geometry);

/**
 * Whether a geometry is one face in the figure's plane that uses every vertex, and the binds agree
 * with it.
 *
 * @return nothing, or a failure that says what is wrong, to follow the attachment's name
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> checkPolygon(const v3d::brep::BRep* geometry, const std::vector<Mesh::Bind>& binds);

};  // namespace v3d::editor::scene::item::flat::outline
