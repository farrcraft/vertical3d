/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>

#include "Options.h"
#include "Built.h"
#include "Polygons.h"

/**
 * Building a mesh from a file's polygons: the input, the options, and what is made.
 **/
namespace v3d::brep::build {

/**
 * Build a mesh from polygons.
 *
 * Points at exactly the same position become one vertex, and -0 is the same position as 0, unless
 * the options say not to weld them. Two corners in a row at one vertex count once. Faces that meet
 * along an edge are paired across it, and an edge with only one face is the mesh's boundary. Each
 * face's normal is found from its points. Each corner keeps the values the input's corner
 * attributes give it. Where the input gives normals, setNormals() lights each corner by its own,
 * making faces flat or smooth, edges sharp and custom normals to match. Otherwise every face is
 * flat. The time taken grows in proportion to the number of corners, apart from sorting the pairs
 * of triangles that could be joined.
 *
 * The input is refused when a count or an index is out of range, or a point is not finite. It is
 * also refused when a corner attribute does not hold one value of its type for each index, or is
 * not on the Corner domain. It is refused when there are normals and not one for each index. It
 * is also
 * refused when a face visits one vertex twice, or two faces run along one edge in the same
 * direction. The last happens where three or more faces meet at an edge, or where neighbouring
 * faces disagree about which side is outside.
 *
 * @return the mesh, or why the input was refused
 **/
[[nodiscard]] std::expected<Built, v3d::type::Failure> mesh(const Polygons& polygons, const Options& options);

};  // namespace v3d::brep::build
