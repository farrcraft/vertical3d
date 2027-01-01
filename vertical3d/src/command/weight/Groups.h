/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>

#include "Change.h"

/*
 * Each function here makes a change to the weight groups of a mesh item's geometry, or of a mesh of
 * a figure. A group is named by its name, and a change to a group the geometry does not have is
 * refused. A change to a linked mesh is refused too, since its groups are its source's.
 */
namespace v3d::editor::command::weight {

/**
 * Add a group after the others, with no point in it.
 * @param name what it is called, or empty for "Group". A name another group has takes a number, as
 *        Scene::unused() gives it
 **/
[[nodiscard]] Change::Made addGroup(const Change::Subject& subject, const std::string& name);

/** A group of a geometry, by the name it has, and the name to give it. **/
struct Renaming final {
    std::string group;
    std::string name;
};

/**
 * Give a group another name, made unique as addGroup() makes it. Its points stay in it, and every
 * joint that follows it goes on doing so. An empty name is refused.
 **/
[[nodiscard]] Change::Made renameGroup(const Change::Subject& subject, const Renaming& renaming);

/**
 * Move a group among the others, whose order is kept. Each point stays in its groups.
 * @param place where it goes, from 0 for the first. A place past the last is refused
 **/
[[nodiscard]] Change::Made reorderGroup(const Change::Subject& subject, const std::string& group, std::size_t place);

/**
 * Take a group out, and every point out of it. Each point that was in it has its other weights
 * scaled to sum to one, and no joint follows the group any more.
 **/
[[nodiscard]] Change::Made removeGroup(const Change::Subject& subject, const std::string& group);

};  // namespace v3d::editor::command::weight
