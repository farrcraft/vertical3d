/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slider.h"

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Clock.h>
#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Placed.h>
#include <api/animation/internal/Property.h>
#include <api/animation/internal/Range.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>

namespace v3d::animation::constraint {

Slider::Slider(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
    if (!constraint().writes.empty()) {
        reference_.joints.resize(static_cast<std::size_t>(constraint().writes.back()) + 1);
        sample(*settings_.clip, settings_.reference, &reference_);
    }
}

const Slider::Settings& Slider::settings() const noexcept {
    return settings_;
}

Constraint Slider::constraintOf(const Settings& settings) {
    std::set<std::uint16_t> joints;
    float end = 0.0F;
    if (settings.clip) {
        end = settings.clip->duration;
        for (const Channel& channel : settings.clip->channels) {
            joints.insert(channel.joint);
        }
    }
    Constraint made{ .name = settings.name,
        .writes = { joints.begin(), joints.end() },
        .numbers = { settings.weight, settings.time, settings.inputStart, settings.inputEnd, settings.timeStart, settings.timeEnd.value_or(end) },
        .switches = { settings.on, settings.add, settings.loop } };
    if (settings.source && !joints.contains(settings.source->joint)) {
        made.reads.push_back(settings.source->joint);
    }
    return made;
}

float Slider::timeOf(const Values& values, const Solved& pose) const {
    const bool loop = values.switches[LOOP];
    float time = values.numbers[TIME];
    if (settings_.source) {
        const internal::Range range{ .inputStart = values.numbers[INPUT_START],
            .inputEnd = values.numbers[INPUT_END],
            .outputStart = values.numbers[TIME_START],
            .outputEnd = values.numbers[TIME_END] };
        const Source& source = *settings_.source;
        const internal::Placed placed(pose, source.joint, source.space);
        time = range.mapped(internal::Property(source.property).within(range, placed.place(), source.rest), !loop);
    }
    return std::isfinite(time) ? Clock(settings_.clip->duration, loop).sample(time) : time;
}

void Slider::solve(const Values& values, const Subject& /*subject*/, Solved* pose) const {
    if (constraint().writes.empty()) {
        return;
    }
    const float time = timeOf(values, *pose);
    if (!std::isfinite(time)) {
        return;
    }
    Pose base;
    base.joints.reserve(reference_.joints.size());
    for (std::size_t joint = 0; joint < reference_.joints.size(); joint++) {
        base.joints.push_back(pose->local(joint));
    }
    const bool adds = values.switches[ADD];
    // sampled over the reference, what the clip does not key has no change
    Pose frame = adds ? reference_ : base;
    sample(*settings_.clip, time, &frame);
    const Pose posed = adds ? animation::add(base, difference(frame, reference_), values.weight()) : blend(base, frame, values.weight());
    for (const std::uint16_t joint : constraint().writes) {
        pose->place(joint, posed.joints[joint]);
    }
}

};  // namespace v3d::animation::constraint
