/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Physics.h"

#include <api/animation/Spring.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Swing.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Subject.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig::constraint {

namespace {

using animation::internal::Swing;

/**
 * The weights on x and y, each times the weight of the whole constraint, and 0 on z.
 **/
glm::vec3 translationOf(const animation::constraint::Values& values) {
    return glm::vec3(animation::internal::held(values.numbers[Physics::TRANSLATION]),
        animation::internal::held(values.numbers[Physics::TRANSLATION + 1]), 0.0F) * values.weight();
}

/**
 * A step with nothing out of the rig's plane.
 **/
Spring::Step flattened(const Spring::Step& step) {
    Spring::Step flat = step;
    for (glm::length_t column = 0; column < 4; column++) {
        flat.moved[column].z = 0.0F;
    }
    flat.wind.z = 0.0F;
    flat.gravity.z = 0.0F;
    return flat;
}

/**
 * A joint's frame, with its x axis along the joint's. It is turned over for a mirrored joint, so
 * that a turn held in it goes the same way as the joint's own.
 **/
glm::quat frameOf(const glm::mat3& world) {
    const glm::quat facing = glm::angleAxis(std::atan2(world[0].y, world[0].x), glm::vec3(0.0F, 0.0F, 1.0F));
    return glm::determinant(glm::mat2(world)) < 0.0F ? facing * glm::angleAxis(glm::pi<float>(), glm::vec3(1.0F, 0.0F, 0.0F)) : facing;
}

/**
 * An axis turned by an angle.
 **/
glm::vec2 turned(const glm::vec3& axis, float angle) {
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    return { (axis.x * cosine) - (axis.y * sine), (axis.x * sine) + (axis.y * cosine) };
}

};  // namespace

Physics::Physics(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Physics::Settings& Physics::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint Physics::constraintOf(const Settings& settings) {
    const Tuning& tuning = settings.tuning;
    return { .name = settings.name,
        .reads = {},
        .writes = { settings.joint },
        .numbers = { settings.weight, tuning.inertia, tuning.strength, tuning.damping, tuning.mass, tuning.wind, tuning.gravity, tuning.limit,
            settings.translation.x, settings.translation.y, settings.rotation, settings.scale, settings.shear },
        .switches = { settings.on } };
}

void Physics::advance(const animation::constraint::Values& values, const Subject& subject, const Spring::Step& step, const Solved& pose,
    Spring* spring) const {
    const glm::mat3& world = pose.world(settings_.joint);
    const glm::vec2 axis(world[0]);
    const float size = glm::length(axis);
    const Swing::Joint joint{
        .origin = glm::vec3(glm::vec2(world[2]), 0.0F),
        .along = Swing::unit(glm::vec3(axis, 0.0F)),
        .length = size * std::max(animation::internal::finiteOr(subject.rig.joints[settings_.joint].length, 0.0F), 0.0F),
        .frame = frameOf(world)
    };
    Swing(joint, Swing::tuningOf(values.numbers), translationOf(values)).advance(flattened(step), spring);
}

void Physics::solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const {
    const Spring& spring = subject.spring;
    if (!Swing::moves(spring)) {
        return;
    }
    const float rotation = animation::internal::held(values.numbers[ROTATION]) * values.weight();
    const float scale = animation::internal::held(values.numbers[SCALE]) * values.weight();
    const float shear = animation::internal::held(values.numbers[SHEAR]) * values.weight();
    glm::mat3 world = pose->world(settings_.joint);
    // a mirrored joint's own turn goes the other way in the rig's space
    const float turn = glm::determinant(glm::mat2(world)) < 0.0F ? -spring.turn.z : spring.turn.z;
    const float grown = std::max(1.0F + (spring.stretch * scale), 0.0F);
    world[0] = glm::vec3(turned(world[0], turn * (rotation + shear)) * grown, 0.0F);
    world[1] = glm::vec3(turned(world[1], turn * rotation), 0.0F);
    world[2] += spring.offset * translationOf(values);
    pose->place(settings_.joint, world);
}

};  // namespace v3d::animation::rig::constraint
