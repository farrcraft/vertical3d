/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include "Reach.h"

namespace v3d::animation::rig::internal {

/**
 * Write the joint transforms a clip keys into a pose.
 *
 * This and the functions below skip a malformed track and one that names what the pose or the rig
 * lacks.
 **/
void sampleJoints(const Clip& clip, float time, Pose* pose);

/**
 * Write what a clip keys that can be mixed into a pose: joint transforms, colours, deform
 * weights and constraints' numbers.
 **/
void sampleNumbers(const Rig& rig, const Clip& clip, float time, Pose* pose);

/**
 * Write what each joint inherits, for the joints a clip reaches.
 **/
void sampleInherits(const Clip& clip, float time, const Reach& reach, Pose* pose);

/**
 * Write the switches a clip keys, for the constraints it reaches.
 **/
void sampleSwitches(const Clip& clip, float time, const Reach& reach, Pose* pose);

/**
 * Write the attachment each slot shows and the image of its sequence, for the slots a clip reaches.
 **/
void sampleShown(const Rig& rig, const Clip& clip, float time, const Reach& reach, Pose* pose);

/**
 * Write the draw order.
 **/
void sampleOrder(const Clip& clip, float time, Pose* pose);

};  // namespace v3d::animation::rig::internal
