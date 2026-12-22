/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Mixer.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <span>

namespace v3d::animation::rig {

/**
 * Write the pose a mixer's layers make over a rig's pose, from the lowest layer to the highest.
 *
 * Joints, colours, deform weights and constraints' numbers are mixed. The rest cannot be, so on
 * each layer the entry playing gives it, where its clip keys it. An entry being faded from keeps
 * its attachments, their sequences and its draw order until it reaches its thresholds, over every
 * entry after it.
 *
 * A mask weighs a slot as it weighs the slot's joint, and a constraint as the first joint it
 * poses. It does not weigh the draw order. An entry at a weight of 0 changes nothing.
 *
 * @param rig the slots, their joints and the attachments, which the clips' tracks index
 * @param mixer what plays
 * @param clips the clips its entries index. An entry whose clip lies past the end changes nothing
 * @param pose holds the pose the lowest layer plays over, usually from rest(), and is written to
 **/
void sample(const Rig& rig, const Mixer& mixer, std::span<const Clip> clips, Pose* pose);

};  // namespace v3d::animation::rig
