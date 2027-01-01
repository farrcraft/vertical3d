/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>

#include <expected>
#include <vector>

#include "Taken.h"
#include "Within.h"

#include <glm/mat4x4.hpp>

namespace v3d::brep::weight {

/**
 * Give points the weights another mesh's surface has at the place nearest to each.
 *
 * The weights at a place inside a triangle are mixed from those of its three points. Groups are
 * matched by name, and one the mesh does not have is added after its own. Each point leaves every
 * group its new weights are not in. The locked groups keep their weights, so a point's weights may
 * then not sum to one.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param from the mesh the weights come from
 * @param toSource takes a point from the space of the mesh to the space of the other
 * @param locked the groups of the mesh that are locked
 * @return whether a group was added or a weight changed, or why nothing was. It refuses a point or
 *         a group the mesh does not hold, a WEIGHTS attribute of either mesh that does not hold
 *         weights, and another mesh with no face
 **/
[[nodiscard]] Assigned transfer(BRep& mesh, const std::vector<Index>& points, const BRep& from, const glm::mat4& toSource,
    const std::vector<Index>& locked);

/**
 * Give the points that are near another mesh's surface the weights it has at the place nearest to
 * each. A point that is further off keeps its weights.
 *
 * The weights are mixed as transfer() mixes them, and groups are matched by the pairs given. A
 * point in the place of one of the other mesh's points takes that point's list alone, so the two
 * lists are equal. No group is added. Each point taken leaves every group its new weights are not
 * in, one that is in no pair included. To keep the weights of such a group, lock it. The locked
 * groups keep their weights, so a point's weights may then not sum to one.
 *
 * Where several groups give to one and any sum is above 1, all the weights the point is given are
 * divided by the greatest sum. They keep their proportions.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param from the mesh the weights come from, which can be the same one
 * @param within how near a point has to be, and which groups match
 * @param locked the groups of the mesh that are locked
 * @return the points taken, or why nothing was changed. It refuses a point or a group either mesh
 *         does not hold, a group of the other mesh in two pairs, and a distance that is negative
 *         or not finite. It also refuses a WEIGHTS attribute of either mesh that does not hold
 *         weights, and another mesh with no face
 **/
[[nodiscard]] std::expected<Taken, v3d::type::Failure> transferWithin(BRep& mesh, const std::vector<Index>& points, const BRep& from, const Within& within,
    const std::vector<Index>& locked);

/**
 * Give points a weight in one group that is the mirror image of another group's.
 *
 * Each point takes the weight the first group has across the plane, at the place on the mesh's
 * surface nearest to the point's reflection. Every weight is read before any is changed. With one
 * group for both, points on one side of the plane therefore take the weights of the other side.
 * Only the second group's weights change.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change, which are those the image falls on
 * @param from the group whose weights are mirrored
 * @param to the group the points are given them in, such as the one oppositeOf() names
 * @param plane the mirror, in the mesh's own space. Its normal need not be a unit vector
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It refuses a point or a group the mesh does
 *         not hold, and a second group that is locked. It refuses a WEIGHTS attribute that does not
 *         hold weights, a plane with no normal and a mesh with no face
 **/
[[nodiscard]] Assigned mirror(BRep& mesh, const std::vector<Index>& points, Index from, Index to, const v3d::type::geometry::Plane& plane,
    const std::vector<Index>& locked);

};  // namespace v3d::brep::weight
