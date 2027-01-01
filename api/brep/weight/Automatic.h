/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <expected>
#include <vector>

#include "Bones.h"
#include "Part.h"
#include "Spread.h"
#include "Weighed.h"

namespace v3d::brep::weight {

/**
 * Of a point's joints, each whose share would be below this part of the greatest one is left out.
 **/
inline constexpr float SMALLEST_SHARE = 0.01F;

/**
 * Weigh points by how far each joint is from them through the inside of the mesh.
 *
 * The mesh is divided into a grid of cubic cells. A cell is in the mesh when a face passes through
 * it, or when its centre is enclosed along two of the three axes. A tube with open ends therefore
 * has an inside, and so does a mesh of several pieces, one that crosses itself, and one where more
 * than two faces meet at an edge. A flat mesh is one layer of cells.
 *
 * The distance from a bone to a point is the length of a path of straight lines that stays in the
 * mesh's cells. Pieces whose cells touch are joined. A joint's share of a point is one over its
 * distance to the power Spread::falloff, and the shares are scaled to sum to one.
 *
 * Only the joints' groups change. The locked groups keep their weights, and the joints share what
 * those leave, as normalize() does. A point that no joint reaches keeps its weights, and is
 * reported. The same mesh, joints and settings give the same weights on every run.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param joints the joints, each with a group of its own
 * @param spread how distances become weights
 * @param locked the groups that are locked. A joint whose group is locked is left out
 * @return what was weighed, or why nothing was. It refuses a point or a group the mesh does not
 *         hold, two joints with one group, and no joint whose group can change. It refuses a place
 *         that is not finite and a setting out of its range. It also refuses a WEIGHTS attribute
 *         that does not hold weights, and a mesh with no face or no size
 **/
[[nodiscard]] std::expected<Weighed, v3d::type::Failure> automatic(BRep& mesh, const std::vector<Index>& points,
    const std::vector<Bones>& joints, const Spread& spread, const std::vector<Index>& locked);

/**
 * Weigh points of several meshes as if the meshes were one.
 *
 * One grid is laid over all the meshes, where Part::placed puts them. A distance runs from one
 * mesh into another where their cells touch, so a bone in one reaches the points of the other.
 * Meshes whose cells do not touch are weighed apart. The resolution and the least distance are
 * measured against the longest side of all the meshes together.
 *
 * In every other way each mesh is weighed as the function for one mesh weighs it. Two points in
 * one place on two meshes get the same shares when both meshes have a group for the same joints
 * and lock none. Rounding by Part::placed can still leave a share near SMALLEST_SHARE out of one
 * of them.
 *
 * @param parts the meshes, each given once
 * @param joints the bones of each joint, in the space the meshes share
 * @param spread how distances become weights
 * @return what was weighed in each mesh, in the order of the parts, or why nothing was. A joint
 *         outside every mesh is reported by its group in each. It refuses what the function for
 *         one mesh refuses. It also refuses no mesh, a mesh given twice, a list of groups that is
 *         not as long as the joints, and a mesh with points to change and no joint whose group
 *         can change
 **/
[[nodiscard]] std::expected<std::vector<Weighed>, v3d::type::Failure> automatic(const std::vector<Part>& parts,
    const std::vector<std::vector<Bones::Segment>>& joints, const Spread& spread);

};  // namespace v3d::brep::weight
