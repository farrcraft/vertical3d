/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layers.h"

#include <api/animation/Mixer.h>
#include <api/animation/rig/internal/Frame.h>
#include <api/animation/rig/internal/Mix.h>
#include <api/animation/rig/internal/Reach.h>
#include <api/animation/rig/internal/Sample.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Clip.h"
#include "Pose.h"
#include "Rig.h"

namespace v3d::animation::rig {

namespace {

internal::Reach reachOf(const Mixer::Entry& entry) {
    return { .mask = entry.mask.get(), .weight = entry.weight };
}

internal::Frame frameOf(const Mixer::Entry& entry, std::span<const Clip> clips) {
    return { .clip = entry.clip < clips.size() ? &clips[entry.clip] : nullptr,
        .time = entry.begin + entry.time,
        .reference = entry.begin,
        .adds = entry.adds,
        .reach = reachOf(entry) };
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
 * Mix what can be mixed of a layer's entries over the pose below.
 **/
void mixNumbers(const Rig& rig, std::span<const Mixer::Entry> entries, std::span<const Clip> clips, Pose* pose) {
    std::vector<Pose> overs;
    overs.reserve(entries.size());
    for (const Mixer::Entry& entry : entries) {
        overs.push_back(frameOf(entry, clips).keyed(rig, *pose));
    }
    Pose below = *pose;
    for (std::size_t slot = 0; slot < below.slots.size(); slot++) {
        internal::bend(rig, bentMesh(rig, entries, overs, below, slot), &below.slots[slot]);
    }
    for (std::size_t index = 0; index < entries.size(); index++) {
        internal::bendAs(below, &overs[index]);
        const Pose alone = frameOf(entries[index], clips).laid(rig, below, overs[index]);
        *pose = index == 0 ? alone : internal::mixed(rig, *pose, alone, { .weight = entries[index].share() });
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
