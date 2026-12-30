/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include "Reach.h"

namespace v3d::animation::rig::internal {

/**
 * Two joints mixed, angles the short way round. What the joint inherits is from's, except at a
 * weight of 1 or more, which gives to.
 **/
Pose::Joint mixed(const Pose::Joint& from, const Pose::Joint& to, float weight);

/**
 * The change from a reference joint to a joint, held as a joint: how far it moved, how far it
 * turned, and the factor it grew by on each axis. A reference scale of 0 gives a factor of 1. A
 * turn of more than half a circle is kept.
 **/
Pose::Joint difference(const Pose::Joint& joint, const Pose::Joint& reference);

/**
 * A joint with a weighted change added. What it inherits is the base's.
 **/
Pose::Joint added(const Pose::Joint& base, const Pose::Joint& change, float weight);

/**
 * Two slots' colours and deform weights mixed. A mesh that only one slot bends mixes from or to
 * weights of 0. The rest is from's.
 **/
Pose::Slot mixed(const Pose::Slot& from, const Pose::Slot& to, float weight);

/**
 * The change from a reference slot to a slot, held as a slot: how far its colours and its deform
 * weights went. The rest is the slot's own.
 **/
Pose::Slot difference(const Pose::Slot& slot, const Pose::Slot& reference);

/**
 * A slot with a weighted change of its colours and deform weights added. A colour is held between
 * 0 and 1, or at the base's own where that is outside. The rest is the base's.
 **/
Pose::Slot added(const Pose::Slot& base, const Pose::Slot& change, float weight);

/**
 * Two poses' joints, slots and constraints' numbers mixed, each by its reach. The rest is from's.
 **/
Pose mixed(const Rig& rig, const Pose& from, const Pose& to, const Reach& reach);

};  // namespace v3d::animation::rig::internal
