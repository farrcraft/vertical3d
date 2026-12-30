/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Locks.h"

#include <api/brep/BRep.h>
#include <api/brep/weight/Groups.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <string>
#include <vector>

namespace v3d::editor::control::rig {

/**
 **/
std::vector<std::string> locksOf(const tool::WeightBrush* brush, const v3d::brep::BRep& geometry) {
    std::vector<std::string> held = brush == nullptr ? std::vector<std::string>() : brush->painting().locked;
    std::erase_if(held, [&geometry](const std::string& name) { return !v3d::brep::weight::groupNamed(geometry, name); });
    return held;
}

};  // namespace v3d::editor::control::rig
