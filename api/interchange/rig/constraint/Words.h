/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Space.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <boost/json.hpp>

#include "Fields.h"
#include "Joints.h"

// What a skeleton's constraints and a rig's have in V3D_rig in the same words.
namespace v3d::interchange::rig::constraint {

/**
 * The constraints a model or a rig lists, or none when it has no list.
 *
 * @param holder the object with the array of constraints
 * @return the constraints, no more than a skeleton can hold, or why not
 **/
std::expected<std::vector<boost::json::object>, v3d::type::Failure> constraintsOf(const boost::json::object& holder);

/**
 * How a reason names a constraint: by its name when it has one, and its place in the list.
 **/
std::string calledAt(const boost::json::object& constraint, std::size_t index);

/**
 * The spaces a joint is read or posed in, by name.
 **/
const std::map<std::string, v3d::animation::constraint::Space, std::less<>>& spaces();

/**
 * How a path lays its joints.
 **/
v3d::animation::constraint::Layout layoutOf(Fields* fields);

/**
 * Give a constraint the fields layoutOf() reads a layout from.
 **/
void write(const v3d::animation::constraint::Layout& layout, boost::json::object* constraint);

/**
 * How a joint springs.
 *
 * @param fields the constraint, whose fields are read
 * @param usual what a field left out is
 **/
v3d::animation::constraint::Physics::Tuning tuningOf(Fields* fields, const v3d::animation::constraint::Physics::Tuning& usual);

/**
 * Give a constraint the fields tuningOf() reads a tuning from.
 **/
void write(const v3d::animation::constraint::Physics::Tuning& tuning, boost::json::object* constraint);

/**
 * Refuse a chain for inverse kinematics that is not one joint, or two with the second below the
 * first.
 **/
void chain(const Joints& joints, const std::vector<std::uint16_t>& listed, Fields* fields);

/**
 * Refuse a longer chain for inverse kinematics that lists a joint which does not stand below the
 * one before it.
 **/
void linked(const Joints& joints, const std::vector<std::uint16_t>& listed, Fields* fields);

/**
 * Refuse a path that lists a joint before one it stands below.
 **/
void inOrder(const Joints& joints, const std::vector<std::uint16_t>& listed, Fields* fields);

};  // namespace v3d::interchange::rig::constraint
