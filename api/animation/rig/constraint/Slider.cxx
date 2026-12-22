/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slider.h"

#include <api/animation/Clock.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Range.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Subject.h>
#include <api/animation/rig/internal/Frame.h>
#include <api/animation/rig/internal/Property.h>
#include <api/animation/rig/internal/Reach.h>
#include <api/animation/rig/internal/Sample.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace v3d::animation::rig::constraint {

Slider::Slider(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings),
    slots_(slotsOf(settings)) {
}

const Slider::Settings& Slider::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint Slider::constraintOf(const Settings& settings) {
    std::set<std::uint16_t> joints;
    float end = 0.0F;
    if (settings.clip) {
        end = settings.clip->duration;
        for (const Clip::JointChannel& channel : settings.clip->joints) {
            joints.insert(channel.joint);
        }
        for (const Clip::InheritTrack& track : settings.clip->inherits) {
            joints.insert(track.joint);
        }
    }
    animation::constraint::Constraint made{ .name = settings.name,
        .writes = { joints.begin(), joints.end() },
        .numbers = { settings.weight, settings.time, settings.inputStart, settings.inputEnd, settings.timeStart, settings.timeEnd.value_or(end) },
        .switches = { settings.on, settings.add, settings.loop } };
    if (settings.source && !joints.contains(settings.source->joint)) {
        made.reads.push_back(settings.source->joint);
    }
    return made;
}

std::vector<std::uint16_t> Slider::slotsOf(const Settings& settings) {
    std::set<std::uint16_t> slots;
    const auto add = [&slots](const auto& tracks) {
        for (const auto& track : tracks) {
            slots.insert(track.slot);
        }
    };
    if (settings.clip) {
        add(settings.clip->colours);
        add(settings.clip->attachments);
        add(settings.clip->deforms);
        add(settings.clip->sequences);
    }
    return { slots.begin(), slots.end() };
}

float Slider::timeOf(const animation::constraint::Values& values, const Solved& pose) const {
    const bool loop = values.switches[LOOP];
    float time = values.numbers[TIME];
    if (settings_.source) {
        const animation::internal::Range range{ .inputStart = values.numbers[INPUT_START],
            .inputEnd = values.numbers[INPUT_END],
            .outputStart = values.numbers[TIME_START],
            .outputEnd = values.numbers[TIME_END] };
        const Source& source = *settings_.source;
        const internal::Reading reading{ .joint = source.joint, .property = source.property, .space = source.space };
        time = range.mapped(reading.in(pose, range), !loop);
    }
    return std::isfinite(time) ? Clock(settings_.clip->duration, loop).sample(time) : time;
}

void Slider::solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const {
    if (!settings_.clip) {
        return;
    }
    const float time = timeOf(values, *pose);
    if (!std::isfinite(time)) {
        return;
    }
    const Rig& rig = subject.rig;
    const Clip& clip = *settings_.clip;
    const internal::Reach reach{ .weight = values.weight() };
    const internal::Frame frame{ .clip = &clip, .time = time, .reference = settings_.reference, .adds = values.switches[ADD], .reach = reach };
    Pose below = pose->pose();
    Pose over = frame.keyed(rig, below);
    for (std::size_t slot = 0; slot < below.slots.size(); slot++) {
        // a mesh nothing has bent yet is bent from its own shape
        if (over.slots[slot].deformed >= 0) {
            internal::bend(rig, over.slots[slot].deformed, &below.slots[slot]);
        }
    }
    internal::bendAs(below, &over);
    Pose posed = frame.laid(rig, below, over);
    internal::sampleInherits(clip, time, reach, &posed);
    internal::sampleShown(rig, clip, time, reach, &posed);
    internal::sampleOrder(clip, time, &posed);
    internal::sampleSwitches(clip, time, reach, &posed);

    for (const std::uint16_t joint : constraint().writes) {
        pose->place(joint, posed.joints[joint]);
    }
    for (const std::uint16_t slot : slots_) {
        if (slot < posed.slots.size()) {
            pose->show(slot, posed.slots[slot]);
        }
    }
    pose->reorder(posed.order);
    for (std::size_t index = 0; index < posed.constraints.size(); index++) {
        pose->steer(index, posed.constraints[index]);
    }
}

};  // namespace v3d::animation::rig::constraint
