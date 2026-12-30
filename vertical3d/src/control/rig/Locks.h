/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <string>
#include <vector>

namespace v3d::editor::control::rig {

/**
 * @param brush what holds the locks, or null for none
 * @return the names of a geometry's weight groups that are locked. A lock on a name the geometry
 *         does not have is left out, since a change of weights refuses one
 **/
std::vector<std::string> locksOf(const tool::WeightBrush* brush, const v3d::brep::BRep& geometry);

};  // namespace v3d::editor::control::rig
