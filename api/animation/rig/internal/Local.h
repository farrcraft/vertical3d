/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>

namespace v3d::animation::rig::internal {

/**
 * A joint's local transform in a pose, or its setup one for a joint past the pose's end.
 **/
Pose::Joint localOf(const Rig& rig, const Pose& pose, std::size_t index);

};  // namespace v3d::animation::rig::internal
