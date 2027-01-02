/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Copied.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/constraint/List.h>

#include <vector>

namespace v3d::editor::command::constraint {

/**
 * A scene's constraints with a copy of each that poses only items that were copied. A copy comes
 * straight after its original. It poses the copies of the items, and follows the copy of what the
 * original follows, or that item itself when it was not copied.
 *
 * The curves of the copied constraints' numbers are given their paths, and those of a constraint
 * that is not copied are taken off the copied items.
 *
 * @param list the scene's constraints
 * @param copied the items' copies. Each copied constraint takes its next id
 * @param entries the copied items, with their originals' curves
 **/
scene::constraint::List copies(const scene::constraint::List& list, Copied* copied, std::vector<Insert::Entry>* entries);

};  // namespace v3d::editor::command::constraint
