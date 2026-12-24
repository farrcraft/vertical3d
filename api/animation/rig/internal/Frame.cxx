/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Frame.h"

#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Mesh.h>

#include <cstddef>
#include <cstdint>
#include <variant>

#include "Mix.h"
#include "Sample.h"

namespace v3d::animation::rig::internal {

Pose Frame::keyed(const Rig& rig, const Pose& below) const {
    Pose over = below;
    for (Pose::Slot& slot : over.slots) {
        slot.deformed = -1;
        slot.deform.clear();
    }
    if (clip != nullptr) {
        sampleNumbers(rig, *clip, time, &over);
    }
    return over;
}

Pose Frame::laid(const Rig& rig, const Pose& below, const Pose& over) const {
    if (!adds) {
        return mixed(rig, below, over, reach);
    }
    // both are sampled over one pose, so what the clip does not key has no change
    Pose from = Frame{ .clip = clip, .time = reference }.keyed(rig, below);
    bendAs(below, &from);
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

void bend(const Rig& rig, std::int32_t mesh, Pose::Slot* slot) {
    if (slot->deformed != mesh) {
        slot->deformed = mesh;
        slot->deform.clear();
    }
    if (mesh < 0 || static_cast<std::size_t>(mesh) >= rig.attachments.size()) {
        return;
    }
    if (const attachment::Mesh* bent = std::get_if<attachment::Mesh>(&rig.attachments[static_cast<std::size_t>(mesh)])) {
        slot->deform.resize(bent->targets.size(), 0.0F);
    }
}

void bendAs(const Pose& below, Pose* over) {
    for (std::size_t slot = 0; slot < below.slots.size(); slot++) {
        if (over->slots[slot].deformed != below.slots[slot].deformed) {
            over->slots[slot].deformed = below.slots[slot].deformed;
            over->slots[slot].deform = below.slots[slot].deform;
        }
    }
}

};  // namespace v3d::animation::rig::internal
