/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Change.h"
#include "Mirroring.h"

/*
 * Each function here makes a change to the weights of some points of a mesh item's geometry, or of
 * a mesh of a figure. A group is named by its name. A point, or a group, that the geometry does not
 * have is refused, and so is a change to a group that is locked. A linked mesh is refused, since
 * its weights are its source's.
 *
 * The points that a weld holds are left out, and the message names the mesh that weighs them. A
 * change is refused when a weld holds every point it is given.
 */
namespace v3d::editor::command::weight {

/**
 * The points a change is to, and what it leaves as it is.
 *
 * With whole set, each of the points has its weights scaled to sum to one after the change. The
 * group that was changed keeps its new weight where the point's other groups can take the
 * difference. Where they cannot, since the point is in no other group or those are locked, the
 * group changed takes it.
 **/
struct Points final {
    std::vector<v3d::brep::Index> points;
    std::vector<std::string> locked{};      /**< the groups whose weights stay as they are **/
    bool whole = true;
};

/**
 * Give the points a weight in a group, clamped to 0 to 1. 0 takes them out of it.
 **/
[[nodiscard]] Change::Made set(const Change::Subject& subject, const Points& points, const std::string& group, float weight);

/**
 * Add an amount to the points' weights in a group, which may be negative.
 **/
[[nodiscard]] Change::Made add(const Change::Subject& subject, const Points& points, const std::string& group, float amount);

/**
 * Multiply the points' weights in a group.
 **/
[[nodiscard]] Change::Made scale(const Change::Subject& subject, const Points& points, const std::string& group, float factor);

/**
 * Scale each point's weights to sum to one, whatever whole says.
 **/
[[nodiscard]] Change::Made normalize(const Change::Subject& subject, const Points& points);

/**
 * Keep the influences of each point with the most weight.
 * @param count how many a point may keep, at least 1
 **/
[[nodiscard]] Change::Made limit(const Change::Subject& subject, const Points& points, std::size_t count);

/**
 * Take each point out of the groups its weight is below a limit in. A point may be left in none.
 **/
[[nodiscard]] Change::Made prune(const Change::Subject& subject, const Points& points, float below);

/**
 * Move each point's weights towards the average of those of the points an edge joins it to.
 * @param group the group to smooth, or empty for every group that is not locked
 * @param strength how far they move, from 0 for not at all to 1 for the average itself
 **/
[[nodiscard]] Change::Made smooth(const Change::Subject& subject, const Points& points, const std::string& group, float strength);

/**
 * Give the points, in one group, the weight another has at their reflection in a plane.
 *
 * A second group the geometry does not have is added. It is refused when no second group is named
 * and the first one's name has no side to turn.
 **/
[[nodiscard]] Change::Made mirror(const Change::Subject& subject, const Points& points, const Mirroring& mirroring);

/**
 * Give the points the weights that another mesh's surface has at the place nearest to each, with
 * both where Target::world() has them. Either can be an item or a figure's mesh.
 *
 * Groups are matched by name, and one the geometry does not have is added. No joint follows a group
 * that was added. It is refused when the other mesh is the same one, has no weight groups, or is
 * scaled to nothing.
 **/
[[nodiscard]] Change::Made copyFrom(const Change::Subject& subject, const Points& points, const Change::Subject& from);

};  // namespace v3d::editor::command::weight
