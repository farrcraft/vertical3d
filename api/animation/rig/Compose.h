/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Pose.h"

#include <glm/mat3x3.hpp>

namespace v3d::animation::rig {

/**
 * A joint's transform in its rig's space, from its place relative to its parent. It takes from the
 * parent what the joint inherits. world() places every joint of a rig by it.
 *
 * @param local the joint relative to its parent, and what it inherits
 * @param parent the parent in the rig's space, or null for a joint with none, which inherits
 *        nothing
 * @return a 2D affine matrix: the joint's x and y axes and its origin
 **/
glm::mat3 compose(const Pose::Joint& local, const glm::mat3* parent);

/**
 * The place relative to its parent that compose() puts where a joint is to stand.
 *
 * The turn of the x axis becomes the joint's angle, the nearest to the angle it held, and a shear
 * turns the y axis alone. A mirroring becomes a negative scale of y.
 *
 * @param world where the joint is to stand in the rig's space
 * @param parent the parent in the rig's space, or null for none
 * @param local holds what the joint inherits and its last angle, and is written to
 * @return false, with local as it was, when the parent is scaled to nothing
 **/
bool localise(const glm::mat3& world, const glm::mat3* parent, Pose::Joint* local);

};  // namespace v3d::animation::rig
