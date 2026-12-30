/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Frame.h"

#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>

#include "Mix.h"
#include "Sample.h"

namespace v3d::animation::rig::internal {

namespace {

/**
 * The pose below with the numbers a clip keys at a time, or as it is with no clip.
 **/
Pose keyed(const Rig& rig, const Clip* clip, float time, const Pose& below) {
    Pose over = below;
    if (clip != nullptr) {
        sampleNumbers(rig, *clip, time, &over);
    }
    return over;
}

};  // namespace

Pose Frame::laid(const Rig& rig, const Pose& below) const {
    const Pose over = keyed(rig, clip, time, below);
    if (!adds) {
        return mixed(rig, below, over, reach);
    }
    // both are sampled over one pose, so what the clip does not key has no change
    const Pose from = keyed(rig, clip, reference, below);
    Pose pose = below;
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        pose.joints[joint] = added(below.joints[joint], difference(over.joints[joint], from.joints[joint]), reach.joint(joint));
    }
    for (std::size_t slot = 0; slot < pose.slots.size(); slot++) {
        pose.slots[slot] = added(below.slots[slot], difference(over.slots[slot], from.slots[slot]), reach.slot(rig, slot));
    }
    for (std::size_t index = 0; index < pose.constraints.size(); index++) {
        const animation::constraint::Values change = animation::internal::difference(over.constraints[index], from.constraints[index]);
        pose.constraints[index] = animation::internal::added(below.constraints[index], change, reach.joint(below.constraints[index].joint));
    }
    return pose;
}

};  // namespace v3d::animation::rig::internal
