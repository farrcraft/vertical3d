/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/constraint/List.h>

#include <string>

namespace v3d::editor::command::constraint {

/**
 * A name that no constraint of a list has. The name wanted is kept when it is free, and otherwise
 * takes the lowest free number after a dot, as scene::Scene::unused() gives it.
 **/
std::string available(const scene::constraint::List& others, const std::string& wanted);

/**
 * The sentence that says which constraints went with an item they posed, to follow what a change
 * did.
 *
 * @param names their names, or an empty one for none, which gives nothing
 **/
std::string went(const std::string& names);

};  // namespace v3d::editor::command::constraint
