/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mapping.h"

#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Placed.h>
#include <api/animation/internal/Property.h>
#include <api/animation/internal/Range.h>

#include <cmath>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

Mapping::Mapping(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Mapping::Settings& Mapping::settings() const noexcept {
    return settings_;
}

Constraint Mapping::constraintOf(const Settings& settings) {
    Constraint made{ .name = settings.name,
        .writes = { settings.joint },
        .numbers = { settings.weight, settings.inputStart, settings.inputEnd, settings.outputStart, settings.outputEnd },
        .switches = { settings.on, settings.add, settings.clamp } };
    if (settings.source != settings.joint) {
        made.reads.push_back(settings.source);
    }
    return made;
}

void Mapping::solve(const Values& values, const Subject& /*subject*/, Solved* pose) const {
    const internal::Range range{ .inputStart = values.numbers[INPUT_START],
        .inputEnd = values.numbers[INPUT_END],
        .outputStart = values.numbers[OUTPUT_START],
        .outputEnd = values.numbers[OUTPUT_END] };
    const internal::Placed source(*pose, settings_.source, settings_.sourceSpace);
    const float input = internal::Property(settings_.from).within(range, source.place(), settings_.sourceRest);
    const float value = range.mapped(input, values.switches[CLAMP]);
    if (!std::isfinite(value)) {
        return;
    }
    const internal::Placed placed(*pose, settings_.joint, settings_.jointSpace);
    Pose::Joint place = placed.place();
    change(value, values, &place);
    placed.put(place, pose);
}

void Mapping::change(float value, const Values& values, Pose::Joint* place) const {
    const bool add = values.switches[ADD];
    const float weight = values.weight();
    const internal::Property to(settings_.to);
    const glm::length_t axis = to.axis();
    const float own = to.of(*place, settings_.jointRest);
    switch (to.value()) {
        case internal::Property::Value::Translation:
            place->translation[axis] = add ? own + (value * weight) : std::lerp(own, value, weight);
            break;
        case internal::Property::Value::Rotation: {
            const float turn = add ? value : internal::shortest(value - own);
            glm::vec3 about(0.0F);
            about[axis] = 1.0F;
            place->rotation = glm::normalize(place->rotation * glm::angleAxis(turn * weight, about));
            break;
        }
        case internal::Property::Value::Scale:
            place->scale[axis] = add ? own * std::lerp(1.0F, value, weight) : std::lerp(own, value, weight);
            break;
    }
}

};  // namespace v3d::animation::constraint
