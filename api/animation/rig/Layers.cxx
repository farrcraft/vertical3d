/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layers.h"

#include <api/animation/Mixer.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/internal/Mix.h>
#include <api/animation/rig/internal/Reach.h>
#include <api/animation/rig/internal/Sample.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

#include "Clip.h"
#include "Pose.h"
#include "Rig.h"

namespace v3d::animation::rig {

namespace {

internal::Reach reachOf(const Mixer::Entry& entry) {
    return { .mask = entry.mask.get(), .weight = entry.weight };
}

/**
 * The pose below an entry with the numbers its clip keys at a time. A slot whose deform the clip
 * does not key has none.
 **/
Pose keyed(const Rig& rig, const Mixer::Entry& entry, std::span<const Clip> clips, float time, const Pose& below) {
    Pose over = below;
    for (Pose::Slot& slot : over.slots) {
        slot.deformed = -1;
        slot.deform.clear();
    }
    if (entry.clip < clips.size()) {
        internal::sampleNumbers(rig, clips[entry.clip], time, &over);
    }
    return over;
}

/**
 * The mesh whose deform a slot keeps on a layer, as a slot holds the weights of one mesh.
 *
 * It is that of the oldest entry whose attachments hold. With none, it is the one below, and then
 * that of the newest entry fading out.
 **/
std::int32_t bentMesh(const Rig& rig, std::span<const Mixer::Entry> entries, const std::vector<Pose>& overs, const Pose& below, std::size_t slot) {
    std::int32_t fading = -1;
    for (std::size_t index = 0; index < entries.size(); index++) {
        const std::int32_t mesh = overs[index].slots[slot].deformed;
        if (mesh < 0 || reachOf(entries[index]).slot(rig, slot) <= 0.0F) {
            continue;
        }
        if (Mixer::holds(entries.subspan(index + 1), entries[index].attachmentThreshold)) {
            return mesh;
        }
        fading = mesh;
    }
    return below.slots[slot].deformed < 0 ? fading : below.slots[slot].deformed;
}

/**
 * Give a slot weights for a mesh, all 0 when it had none for it.
 **/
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

/**
 * Give each slot whose deform is not for the mesh the pose below bends that pose's weights.
 **/
void bendAs(const Pose& below, Pose* over) {
    for (std::size_t slot = 0; slot < below.slots.size(); slot++) {
        if (over->slots[slot].deformed != below.slots[slot].deformed) {
            over->slots[slot].deformed = below.slots[slot].deformed;
            over->slots[slot].deform = below.slots[slot].deform;
        }
    }
}

/**
 * Two poses' numbers mixed, each joint and slot by its reach.
 **/
Pose mixed(const Rig& rig, const Pose& from, const Pose& to, const internal::Reach& reach) {
    Pose pose = from;
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        pose.joints[joint] = internal::mixed(from.joints[joint], to.joints[joint], reach.joint(joint));
    }
    for (std::size_t slot = 0; slot < pose.slots.size(); slot++) {
        pose.slots[slot] = internal::mixed(from.slots[slot], to.slots[slot], reach.slot(rig, slot));
    }
    for (std::size_t index = 0; index < pose.constraints.size(); index++) {
        pose.constraints[index] = animation::internal::mixed(from.constraints[index], to.constraints[index], reach.joint(from.constraints[index].joint));
    }
    return pose;
}

/**
 * The numbers an entry gives alone, at its weight, over the pose of the layers below.
 *
 * @param over what its clip keys now, bent as below is
 **/
Pose posed(const Rig& rig, const Mixer::Entry& entry, std::span<const Clip> clips, const Pose& below, const Pose& over) {
    const internal::Reach reach = reachOf(entry);
    if (!entry.adds) {
        return mixed(rig, below, over, reach);
    }
    // both are sampled over one pose, so what the clip does not key has no change
    Pose reference = keyed(rig, entry, clips, entry.begin, below);
    bendAs(below, &reference);
    Pose pose = below;
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        pose.joints[joint] = internal::added(below.joints[joint], internal::difference(over.joints[joint], reference.joints[joint]), reach.joint(joint));
    }
    for (std::size_t slot = 0; slot < pose.slots.size(); slot++) {
        pose.slots[slot] = internal::added(below.slots[slot], internal::difference(over.slots[slot], reference.slots[slot]), reach.slot(rig, slot));
    }
    for (std::size_t index = 0; index < pose.constraints.size(); index++) {
        const animation::constraint::Values change = animation::internal::difference(over.constraints[index], reference.constraints[index]);
        pose.constraints[index] = animation::internal::added(below.constraints[index], change, reach.joint(below.constraints[index].joint));
    }
    return pose;
}

/**
 * Mix what can be mixed of a layer's entries over the pose below.
 **/
void mixNumbers(const Rig& rig, std::span<const Mixer::Entry> entries, std::span<const Clip> clips, Pose* pose) {
    std::vector<Pose> overs;
    overs.reserve(entries.size());
    for (const Mixer::Entry& entry : entries) {
        overs.push_back(keyed(rig, entry, clips, entry.begin + entry.time, *pose));
    }
    Pose below = *pose;
    for (std::size_t slot = 0; slot < below.slots.size(); slot++) {
        bend(rig, bentMesh(rig, entries, overs, below, slot), &below.slots[slot]);
    }
    for (std::size_t index = 0; index < entries.size(); index++) {
        bendAs(below, &overs[index]);
        const Pose alone = posed(rig, entries[index], clips, below, overs[index]);
        *pose = index == 0 ? alone : mixed(rig, *pose, alone, { .weight = entries[index].share() });
    }
}

/**
 * Write what cannot be mixed: the newest entry's, and over it what each older one still holds.
 **/
void choose(const Rig& rig, std::span<const Mixer::Entry> entries, std::span<const Clip> clips, Pose* pose) {
    for (std::size_t left = entries.size(); left > 0; left--) {
        const Mixer::Entry& entry = entries[left - 1];
        if (entry.clip >= clips.size() || entry.weight <= 0.0F) {
            continue;
        }
        const Clip& clip = clips[entry.clip];
        const float time = entry.begin + entry.time;
        const std::span<const Mixer::Entry> above = entries.subspan(left);
        if (above.empty()) {
            internal::sampleInherits(clip, time, reachOf(entry), pose);
            internal::sampleSwitches(clip, time, reachOf(entry), pose);
        }
        if (Mixer::holds(above, entry.attachmentThreshold)) {
            internal::sampleShown(rig, clip, time, reachOf(entry), pose);
        }
        if (Mixer::holds(above, entry.drawOrderThreshold)) {
            internal::sampleOrder(clip, time, pose);
        }
    }
}

};  // namespace

void sample(const Rig& rig, const Mixer& mixer, std::span<const Clip> clips, Pose* pose) {
    for (const Mixer::Layer& layer : mixer.layers()) {
        const std::span<const Mixer::Entry> entries = layer.showing();
        if (!entries.empty()) {
            mixNumbers(rig, entries, clips, pose);
            choose(rig, entries, clips, pose);
        }
    }
}

};  // namespace v3d::animation::rig
