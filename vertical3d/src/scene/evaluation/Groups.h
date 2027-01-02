/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/node/SolveNode.h>

#include <map>

#include "Lookup.h"

namespace v3d::editor::scene::evaluation {

/**
 * The groups of items that constraints join, each of which is solved by itself.
 **/
using Groups = std::map<unsigned int, node::SolveNode::Group>;

/**
 * Sort a scene's constraints into groups. A constraint that is off, or that reads an item the scene
 * does not have, is in none.
 *
 * Two constraints are in one group when one poses an item that the other poses or reads, or an item
 * above such a one. What one of them gives then depends on whether the other came before it.
 * Nothing above a group is therefore posed by any constraint, and no group waits for another.
 *
 * @return each group by the first item its first constraint poses, which no other group poses
 **/
Groups groupsOf(const constraint::List& list, const Lookup& lookup);

/**
 * @return the name of the group whose constraints pose each item, by the item
 **/
std::map<unsigned int, unsigned int> posedBy(const Groups& groups);

};  // namespace v3d::editor::scene::evaluation
