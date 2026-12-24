/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>

#include <glm/mat3x3.hpp>

namespace v3d::animation::rig::internal {

/**
 * A joint's local transform in a pose, or its setup one for a joint past the pose's end.
 **/
Pose::Joint localOf(const Rig& rig, const Pose& pose, std::size_t index);

/**
 * A joint's transform in the rig's space, from its local one and its parent's, taking from the
 * parent what the joint inherits.
 *
 * @param local the joint relative to its parent
 * @param parent the parent in the rig's space, or null for none
 **/
glm::mat3 compose(const Pose::Joint& local, const glm::mat3* parent);

/**
 * Work out the local transform that composes to a joint in the rig's space.
 *
 * The turn of the x axis becomes the joint's angle, the nearest to the angle it held, and a shear
 * turns the y axis alone. A mirroring becomes a negative scale of y.
 *
 * @param world the joint in the rig's space
 * @param parent the parent in the rig's space, or null for none
 * @param local holds what the joint inherits, and is written to
 * @return false, with local as it was, when the parent is scaled to nothing
 **/
bool localise(const glm::mat3& world, const glm::mat3* parent, Pose::Joint* local);

};  // namespace v3d::animation::rig::internal
