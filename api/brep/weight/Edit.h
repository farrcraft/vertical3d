/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <cstddef>
#include <optional>
#include <vector>

/*
 * Each function here changes the weights of some points, and leaves every other point as it was.
 * None adds or removes a group. Each takes the groups that are locked, whose weights it does not
 * change. Each makes the WEIGHTS attribute, with every other point in no group, when a point first
 * enters a group.
 *
 * Each refuses, and changes nothing, when the mesh does not hold a point or a group it is given, or
 * when the WEIGHTS attribute does not hold weights. A function that changes one group refuses one
 * that is locked.
 *
 * Only normalize() makes a point's weights sum to one. To keep the sum after a change to one group,
 * call it with that group among those locked. The point's other groups then take the difference.
 */
namespace v3d::brep::weight {

/**
 * How far from one the sum of a point's weights may be and still count as one.
 **/
inline constexpr float WHOLE_TOLERANCE = 1.0e-6F;

/**
 * @return a point's weight in a group, which is 0 when it is not in it or the mesh holds no such
 *         point
 **/
float weightOf(const BRep& mesh, Index point, Index group);

/**
 * Give points a weight in a group.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param group the group whose weights change
 * @param weight the new weight, clamped to 0 to 1. 0 takes the points out of the group
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It also refuses a weight that is not a
 *         number
 **/
[[nodiscard]] Assigned set(BRep& mesh, const std::vector<Index>& points, Index group, float weight, const std::vector<Index>& locked);

/**
 * Add an amount to the weights of points in a group, held within 0 to 1. A point that is not in
 * the group counts as 0.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param group the group whose weights change
 * @param amount what is added. A negative amount lowers the weights
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It also refuses an amount that is not a
 *         number
 **/
[[nodiscard]] Assigned add(BRep& mesh, const std::vector<Index>& points, Index group, float amount, const std::vector<Index>& locked);

/**
 * Multiply the weights of points in a group, held to at most 1.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param group the group whose weights change
 * @param factor what the weights are multiplied by. 0 takes the points out of the group
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It also refuses a factor that is negative
 *         or not finite
 **/
[[nodiscard]] Assigned scale(BRep& mesh, const std::vector<Index>& points, Index group, float factor, const std::vector<Index>& locked);

/**
 * Scale each point's weights so that they sum to one.
 *
 * The locked groups keep their weights, and the others share what those leave, in the proportions
 * they had. Where the locked weights already sum to one or more, the point leaves its other groups.
 * A point in no unlocked group is unchanged, and so is one whose weights sum to one within
 * WHOLE_TOLERANCE.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was
 **/
[[nodiscard]] Assigned normalize(BRep& mesh, const std::vector<Index>& points, const std::vector<Index>& locked);

/**
 * Keep the influences of each point with the most weight, and take the point out of its other
 * groups. The weights that stay are unchanged.
 *
 * A point's locked groups all stay, and count towards how many are kept.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param count how many influences a point may keep, at least 1
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It also refuses a count of 0
 **/
[[nodiscard]] Assigned limit(BRep& mesh, const std::vector<Index>& points, std::size_t count, const std::vector<Index>& locked);

/**
 * Take each point out of the groups its weight is below a limit in. A point may be left in no
 * group.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param below the limit. A weight equal to it stays
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It also refuses a limit that is not a
 *         number
 **/
[[nodiscard]] Assigned prune(BRep& mesh, const std::vector<Index>& points, float below, const std::vector<Index>& locked);

/**
 * Move each point's weights towards the average of those of the points an edge joins it to.
 *
 * Every new weight is made from the weights as they were before the call, so the order of the
 * points does not matter. A point with no edge is unchanged. Where every point's weights sum to one
 * and every group is smoothed, they still do.
 *
 * @param mesh the mesh to change
 * @param points the vertices to change
 * @param group the one group to smooth, or nothing for every group that is not locked
 * @param strength how far the weights move, from 0 for not at all to 1 for the average itself
 * @param locked the groups that are locked
 * @return whether a weight changed, or why nothing was. It also refuses a strength that is not from
 *         0 to 1
 **/
[[nodiscard]] Assigned smooth(BRep& mesh, const std::vector<Index>& points, const std::optional<Index>& group, float strength,
    const std::vector<Index>& locked);

};  // namespace v3d::brep::weight
