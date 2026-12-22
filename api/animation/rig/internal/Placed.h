/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Solved.h>

#include <cstddef>

namespace v3d::animation::rig::internal {

/**
 * A rig's joint in one space, with its shear. In the rig's space its angle is between minus half a
 * circle and half a circle, its shear turns its y axis alone, and a mirroring is a negative scale
 * of y.
 **/
Pose::Joint placeOf(const Solved& pose, std::size_t joint, animation::constraint::Space space);

/**
 * Pose a joint with a place in one space. What it inherits stays as it is.
 **/
void put(const Pose::Joint& place, std::size_t joint, animation::constraint::Space space, Solved* pose);

};  // namespace v3d::animation::rig::internal
