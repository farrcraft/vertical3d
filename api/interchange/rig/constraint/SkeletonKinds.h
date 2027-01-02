/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Solver.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Kind.h"

// What a skeleton's constraints are called in V3D_rig, for what reads them and what writes them.
namespace v3d::interchange::rig::constraint {

/**
 * @param type what V3D_rig calls the kind, such as "ik"
 * @return the kind, or null for one a skeleton does not hold. It lasts as long as the program
 **/
const Kind* skeletonKind(std::string_view type);

/**
 * @return the kind a constraint is, or null for one V3D_rig has no name for
 **/
const Kind* skeletonKind(const v3d::animation::constraint::Solver& solver);

/**
 * The properties of a joint that a mapping or a slider reads or poses, by name.
 **/
const std::map<std::string, v3d::animation::constraint::Mapping::Property, std::less<>>& skeletonProperties();

/**
 * @return the joints that a constraint places from the joint above each, rather than in the
 *         skeleton's space
 **/
std::vector<std::uint16_t> placedLocally(const v3d::animation::constraint::Solver& solver);

};  // namespace v3d::interchange::rig::constraint
