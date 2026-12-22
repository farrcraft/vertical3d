/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mapping.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Range.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/internal/Placed.h>

#include <cmath>

namespace v3d::animation::rig::constraint {

namespace {

/**
 * Where a place holds a property.
 **/
float* valueOf(Pose::Joint* place, Mapping::Property property) {
    switch (property) {
        case Mapping::Property::TranslationX:
            return &place->translation.x;
        case Mapping::Property::TranslationY:
            return &place->translation.y;
        case Mapping::Property::Rotation:
            return &place->rotation;
        case Mapping::Property::ScaleX:
            return &place->scale.x;
        case Mapping::Property::ScaleY:
            return &place->scale.y;
        case Mapping::Property::ShearY:
            return &place->shear.y;
    }
    return &place->rotation;
}

bool isAngle(Mapping::Property property) {
    return property == Mapping::Property::Rotation || property == Mapping::Property::ShearY;
}

bool isScale(Mapping::Property property) {
    return property == Mapping::Property::ScaleX || property == Mapping::Property::ScaleY;
}

};  // namespace

Mapping::Mapping(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Mapping::Settings& Mapping::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint Mapping::constraintOf(const Settings& settings) {
    animation::constraint::Constraint made{ .name = settings.name,
        .writes = { settings.joint },
        .numbers = { settings.weight, settings.inputStart, settings.inputEnd, settings.outputStart, settings.outputEnd },
        .switches = { settings.on, settings.add, settings.clamp } };
    if (settings.source != settings.joint) {
        made.reads.push_back(settings.source);
    }
    return made;
}

void Mapping::solve(const animation::constraint::Values& values, const Subject& /*subject*/, Solved* pose) const {
    const animation::internal::Range range{ .inputStart = values.numbers[INPUT_START],
        .inputEnd = values.numbers[INPUT_END],
        .outputStart = values.numbers[OUTPUT_START],
        .outputEnd = values.numbers[OUTPUT_END] };
    Pose::Joint source = internal::placeOf(*pose, settings_.source, settings_.sourceSpace);
    float input = *valueOf(&source, settings_.from);
    if (settings_.from == Property::Rotation && settings_.sourceSpace == animation::constraint::Space::World) {
        input = range.turned(input);
    }
    const float value = range.mapped(input, values.switches[CLAMP]);
    if (!std::isfinite(value)) {
        return;
    }

    const float weight = values.weight();
    Pose::Joint place = internal::placeOf(*pose, settings_.joint, settings_.jointSpace);
    float* const own = valueOf(&place, settings_.to);
    if (values.switches[ADD]) {
        *own = isScale(settings_.to) ? *own * std::lerp(1.0F, value, weight) : *own + (value * weight);
    } else if (isAngle(settings_.to)) {
        *own += animation::internal::shortest(value - *own) * weight;
    } else {
        *own = std::lerp(*own, value, weight);
    }
    internal::put(place, settings_.joint, settings_.jointSpace, pose);
}

};  // namespace v3d::animation::rig::constraint
