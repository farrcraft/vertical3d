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
#include <span>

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
 * Mix what can be mixed of a layer's entries over the pose below.
 **/
void mixNumbers(const Rig& rig, std::span<const Mixer::Entry> entries, std::span<const Clip> clips, Pose* pose) {
    const Pose below = *pose;
    for (std::size_t index = 0; index < entries.size(); index++) {
        const Pose alone = frameOf(entries[index], clips).laid(rig, below);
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
