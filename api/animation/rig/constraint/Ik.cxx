/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Ik.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Chain.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cmath>
#include <cstdint>
#include <limits>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::constraint {

namespace {

bool hasLength(float length) {
    return std::isfinite(length) && length > std::numeric_limits<float>::min();
}

float angleOf(const glm::vec2& direction) {
    return std::atan2(direction.y, direction.x);
}

/**
 * An angle by the fewest turns, from minus half a circle to half a circle.
 **/
float shortest(float angle) {
    return std::remainder(angle, glm::two_pi<float>());
}

/**
 * A joint turned where it stands.
 **/
glm::mat3 turned(const glm::mat3& world, float angle) {
    const glm::vec2 facing(std::cos(angle), std::sin(angle));
    const glm::mat2 linear = glm::mat2(facing, glm::vec2(-facing.y, facing.x)) * glm::mat2(world);
    return glm::mat3(glm::vec3(linear[0], 0.0F), glm::vec3(linear[1], 0.0F), world[2]);
}

};  // namespace

Ik::Ik(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Ik::Settings& Ik::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint Ik::constraintOf(const Settings& settings) {
    animation::constraint::Constraint made{ .name = settings.name,
        .reads = { settings.target },
        .writes = { settings.first },
        .numbers = { settings.weight, settings.softness },
        .switches = { settings.on, settings.bend, settings.compress, settings.stretch, settings.uniform } };
    if (settings.second.has_value()) {
        made.writes.push_back(*settings.second);
    }
    return made;
}

void Ik::solve(const animation::constraint::Values& values, const Subject& /*subject*/, Solved* pose) const {
    if (settings_.second.has_value()) {
        reach(*settings_.second, values, pose);
    } else {
        aim(values, pose);
    }
}

void Ik::aim(const animation::constraint::Values& values, Solved* pose) const {
    glm::mat3 world = pose->world(settings_.first);
    const glm::vec2 along(world[0]);
    const glm::vec2 wanted = glm::vec2(pose->world(settings_.target)[2]) - glm::vec2(world[2]);
    const float distance = glm::length(wanted);
    if (!hasLength(glm::length(along)) || !std::isfinite(distance)) {
        return;
    }
    const float weight = values.weight();
    const float length = glm::length(along) * settings_.length;
    const float growth =
        animation::internal::Chain::growth(length, distance, values.switches[COMPRESS], values.switches[STRETCH], weight);
    world[0] *= growth;
    if (values.switches[UNIFORM]) {
        world[1] *= growth;
    }
    if (hasLength(distance)) {
        world = turned(world, shortest(angleOf(wanted) - angleOf(along)) * weight);
    }
    pose->place(settings_.first, world);
}

void Ik::reach(std::uint16_t second, const animation::constraint::Values& values, Solved* pose) const {
    const glm::mat3 start = pose->world(settings_.first);
    const glm::mat3 middle = pose->world(second);
    const glm::vec2 upper = glm::vec2(middle[2]) - glm::vec2(start[2]);
    const glm::vec2 lower = glm::vec2(middle[0]) * settings_.length;
    const glm::vec2 wanted = glm::vec2(pose->world(settings_.target)[2]) - glm::vec2(start[2]);
    const float upperLength = glm::length(upper);
    const float lowerLength = glm::length(lower);
    const float distance = glm::length(wanted);
    if (!hasLength(upperLength) || !hasLength(lowerLength) || !std::isfinite(distance)) {
        return;
    }

    const float weight = values.weight();
    const float whole = upperLength + lowerLength;
    const float held = animation::internal::Chain::softened(distance, whole, values.numbers[SOFTNESS]);
    const animation::internal::Chain chain = animation::internal::Chain::bent(upperLength, lowerLength, held);
    const bool mirrored = glm::determinant(glm::mat2(pose->above(settings_.first))) < 0.0F;
    const float side = values.switches[BEND] == mirrored ? -1.0F : 1.0F;

    // a target on the chain's start gives no direction, so the first joint stays where it points
    const bool apart = distance > whole * animation::internal::Chain::NEAREST;
    const float upperTurn = apart ? shortest(angleOf(wanted) - (side * chain.away) - angleOf(upper)) : 0.0F;
    const float lowerAngle = angleOf(upper) + upperTurn + (side * chain.back);
    pose->place(settings_.first, turned(start, upperTurn * weight));

    // the turn is part of the way from where the first joint's turn leaves the second, which stays
    // where it was if it does not inherit a turn
    const rig::Joint::Inherit inherit = pose->local(second).inherit;
    const bool follows = inherit != rig::Joint::Inherit::OnlyTranslation && inherit != rig::Joint::Inherit::NoRotationOrReflection;
    const float carried = follows ? upperTurn : 0.0F;
    const float lowerTurn = carried + shortest(lowerAngle - angleOf(lower) - carried);
    glm::mat3 bent = turned(middle, lowerTurn * weight);
    bent[2] = pose->world(second)[2];
    pose->place(second, bent);
}

};  // namespace v3d::animation::rig::constraint
