/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Physics.h"

#include <api/animation/Solved.h>
#include <api/animation/Spring.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Placed.h>
#include <api/animation/internal/Swing.h>
#include <api/animation/internal/Turn.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::constraint {

namespace {

/**
 * The weights on the axes, each times the weight of the whole constraint.
 **/
glm::vec3 translationOf(const Values& values) {
    const std::vector<float>& numbers = values.numbers;
    return glm::vec3(internal::held(numbers[Physics::TRANSLATION]), internal::held(numbers[Physics::TRANSLATION + 1]),
        internal::held(numbers[Physics::TRANSLATION + 2])) * values.weight();
}

};  // namespace

Physics::Physics(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Physics::Settings& Physics::settings() const noexcept {
    return settings_;
}

Constraint Physics::constraintOf(const Settings& settings) {
    const Tuning& tuning = settings.tuning;
    return { .name = settings.name,
        .reads = {},
        .writes = { settings.joint },
        .numbers = { settings.weight, tuning.inertia, tuning.strength, tuning.damping, tuning.mass, tuning.wind, tuning.gravity, tuning.limit,
            settings.translation.x, settings.translation.y, settings.translation.z, settings.rotation, settings.scale },
        .switches = { settings.on } };
}

void Physics::advance(const Values& values, const Subject& /*subject*/, const Spring::Step& step, const Solved& pose, Spring* spring) const {
    const internal::Placed placed(pose, settings_.joint, Space::World);
    const glm::vec3 end = glm::mat3(placed.matrix()) * settings_.tip;
    const internal::Swing::Joint joint{
        .origin = glm::vec3(placed.matrix()[3]),
        .along = internal::Swing::unit(end),
        .length = glm::length(end),
        .frame = placed.place().rotation
    };
    internal::Swing(joint, internal::Swing::tuningOf(values.numbers), translationOf(values)).advance(step, spring);
}

void Physics::solve(const Values& values, const Subject& subject, Solved* pose) const {
    const Spring& spring = subject.spring;
    if (!internal::Swing::moves(spring)) {
        return;
    }
    const internal::Placed placed(*pose, settings_.joint, Space::World);
    const float rotation = internal::held(values.numbers[ROTATION]) * values.weight();
    const float scale = internal::held(values.numbers[SCALE]) * values.weight();
    glm::mat3 axes(placed.matrix());
    const float length = glm::length(settings_.tip);
    if (length > 0.0F) {
        // only what lies along the joint's length grows
        const glm::vec3 along = settings_.tip / length;
        const float grown = std::max(spring.stretch * scale, -1.0F);
        axes = axes * (glm::mat3(1.0F) + (glm::outerProduct(along, along) * grown));
        const glm::quat& frame = placed.place().rotation;
        axes = glm::mat3_cast(glm::normalize(frame * internal::turnOf(spring.turn * rotation) * glm::conjugate(frame))) * axes;
    }
    glm::mat4 world(axes);
    world[3] = placed.matrix()[3] + glm::vec4(spring.offset * translationOf(values), 0.0F);
    pose->place(settings_.joint, world);
}

};  // namespace v3d::animation::constraint
