/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>
#include <api/animation/Pose.h>
// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <glm/mat4x4.hpp>

namespace v3d::asset::media::internal {

/**
 * @return a node's place in the scene
 **/
glm::mat4 worldOf(const cgltf_node& node);

/**
 * A node's place at rest, from its parent. The specification requires a node that a clip animates
 * to give its transform as a translation, a rotation and a scale. A node given as a matrix is
 * decomposed, which is exact for any matrix without shear.
 **/
v3d::animation::Pose::Joint restOf(const cgltf_node& node);

/**
 * Whether a channel animates a node's translation, rotation or scale.
 **/
bool moves(const cgltf_animation_channel& channel);

/**
 * Read the path, the times and the values of a channel that moves a node. Its joint is left at 0.
 **/
v3d::animation::Channel readChannel(const cgltf_animation_channel& source);

};  // namespace v3d::asset::media::internal
