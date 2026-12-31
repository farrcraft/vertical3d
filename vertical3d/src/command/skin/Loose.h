/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <vector>

namespace v3d::editor::command::skin {

/**
 * @param groups weight groups of the geometry
 * @return the points of a geometry that are in none of the groups, in their order
 **/
std::vector<v3d::brep::Index> loose(const v3d::brep::BRep& geometry, const std::vector<v3d::brep::Index>& groups);

};  // namespace v3d::editor::command::skin
