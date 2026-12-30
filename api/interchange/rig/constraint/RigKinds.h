/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Solver.h>

#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "Kind.h"

// What a rig's constraints are called in V3D_rig, for what reads them and what writes them.
namespace v3d::interchange::rig::constraint {

/**
 * @param type what V3D_rig calls the kind, such as "ik"
 * @return the kind, or null for one a rig does not hold. It lasts as long as the program
 **/
const Kind* rigKind(std::string_view type);

/**
 * @return the kind a constraint is, or null for one V3D_rig has no name for
 **/
const Kind* rigKind(const v3d::animation::rig::constraint::Solver& solver);

/**
 * The properties of a joint that a mapping or a slider reads or poses, by name.
 **/
const std::map<std::string, v3d::animation::rig::constraint::Mapping::Property, std::less<>>& rigProperties();

};  // namespace v3d::interchange::rig::constraint
