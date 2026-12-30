/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

namespace v3d::editor::scene::exchange::cutout {

/**
 * Names with no two alike and none empty. The first of some that are alike keeps the name, and each
 * other takes a number, as Scene::unused() gives it. A note says which was numbered.
 *
 * @param kind what the names are of, such as "joint", which is also what an empty one becomes
 * @param where begins a note, such as "the figure dog"
 **/
std::vector<std::string> distinct(const std::string& kind, const std::vector<std::string>& names, const std::string& where, std::vector<std::string>* notes);

};  // namespace v3d::editor::scene::exchange::cutout
