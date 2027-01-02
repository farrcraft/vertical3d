/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Ik.h"

#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Chain.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Turn.h>

#include <cmath>
#include <cstdint>
#include <optional>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

namespace {

/**
 * Two directions whose angle has a smaller sine than this are taken to be parallel.
 **/
constexpr float PARALLEL = 1e-4F;

};  // namespace

Ik::Ik(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Ik::Settings& Ik::settings() const noexcept {
    return settings_;
}

Constraint Ik::constraintOf(const Settings& settings) {
    Constraint made{ .name = settings.name,
        .reads = { settings.target },
        .writes = { settings.first },
        .numbers = { settings.weight, settings.softness },
        .switches = { settings.on, settings.bend, settings.compress, settings.stretch, settings.uniform } };
    if (settings.pole.has_value()) {
        made.reads.push_back(*settings.pole);
    }
    if (settings.second.has_value()) {
        made.writes.push_back(*settings.second);
    }
    return made;
}

void Ik::solve(const Values& values, const Subject& /*subject*/, Solved* pose) const {
    if (settings_.second.has_value()) {
        reach(*settings_.second, values, pose);
    } else {
        aim(values, pose);
    }
}

void Ik::aim(const Values& values, Solved* pose) const {
    glm::mat4 world = pose->world(settings_.first);
    const glm::vec3 along = glm::mat3(world) * settings_.tip;
    const glm::vec3 wanted = glm::vec3(pose->world(settings_.target)[3]) - glm::vec3(world[3]);
    const float length = glm::length(along);
    const float distance = glm::length(wanted);
    if (!internal::hasLength(length) || !std::isfinite(distance)) {
        return;
    }
    const float weight = values.weight();
    const float growth = internal::Chain::growth(length, distance, values.switches[COMPRESS], values.switches[STRETCH], weight);
    if (values.switches[UNIFORM]) {
        world = world * glm::mat4(glm::mat3(growth));
    } else {
        // the joint grows along its tip and keeps its width
        const glm::vec3 axis = glm::normalize(settings_.tip);
        world = world * glm::mat4(glm::mat3(1.0F) + (glm::outerProduct(axis, axis) * (growth - 1.0F)));
    }
    if (internal::hasLength(distance)) {
        const glm::vec3 from = along / length;
        world = internal::turned(world, aimed(world, from, wanted / distance, *pose, weight));
    }
    pose->place(settings_.first, world);
}

glm::quat Ik::aimed(const glm::mat4& world, const glm::vec3& from, const glm::vec3& onto, const Solved& pose, float weight) const {
    if (settings_.pole.has_value() && settings_.side.has_value()) {
        const glm::vec3 side = glm::mat3(world) * *settings_.side;
        const glm::vec3 about = glm::cross(side, from);
        const float size = glm::length(about);
        // a side that runs along the joint's length cannot be turned to face anything
        if (internal::hasLength(size) && size > PARALLEL * glm::length(side)) {
            return internal::swing(from, onto, about / size, glm::vec3(pose.world(*settings_.pole)[3]) - glm::vec3(world[3]), weight);
        }
    }
    return internal::shortestTurn(from, onto, internal::squareTo(from), weight);
}

void Ik::reach(std::uint16_t second, const Values& values, Solved* pose) const {
    const glm::mat4 start = pose->world(settings_.first);
    const glm::mat4 middle = pose->world(second);
    const glm::vec3 origin(start[3]);
    const glm::vec3 upper = glm::vec3(middle[3]) - origin;
    const glm::vec3 lower = glm::mat3(middle) * settings_.tip;
    const glm::vec3 wanted = glm::vec3(pose->world(settings_.target)[3]) - origin;
    const float upperLength = glm::length(upper);
    const float lowerLength = glm::length(lower);
    const float distance = glm::length(wanted);
    if (!internal::hasLength(upperLength) || !internal::hasLength(lowerLength) || !std::isfinite(distance)) {
        return;
    }

    const bool bend = values.switches[BEND];
    const float weight = values.weight();
    const float whole = upperLength + lowerLength;
    const float held = internal::Chain::softened(distance, whole, values.numbers[SOFTNESS]);
    const internal::Chain chain = internal::Chain::bent(upperLength, lowerLength, held);

    // bend the chain in its own plane, then swing the whole of it onto the target
    const glm::vec3 along = upper / upperLength;
    const glm::vec3 across = lower / lowerLength;
    const float bent = std::atan2(glm::length(glm::cross(along, across)), glm::dot(along, across));
    const glm::vec3 axis = hinge(start, along, across) * (bend ? 1.0F : -1.0F);
    const float turn = chain.back - (bend ? bent : -bent);
    const glm::vec3 tip = glm::angleAxis(chain.away, axis) * along;

    // a target on the chain's start gives no direction, so the chain folds where it stands
    const glm::vec3 onto = distance > whole * internal::Chain::NEAREST ? wanted / distance : tip;
    std::optional<glm::vec3> towards;
    if (settings_.pole.has_value()) {
        towards = (glm::vec3(pose->world(*settings_.pole)[3]) - origin) * (bend ? 1.0F : -1.0F);
    }
    const glm::quat swung = internal::swing(tip, onto, axis, towards, weight);
    pose->place(settings_.first, internal::turned(start, swung));
    pose->place(second, internal::turned(pose->world(second), glm::angleAxis(turn * weight, swung * axis)));
}

glm::vec3 Ik::hinge(const glm::mat4& world, const glm::vec3& along, const glm::vec3& across) {
    const glm::vec3 square = glm::cross(along, across);
    const float sine = glm::length(square);
    if (sine > PARALLEL) {
        return square / sine;
    }
    return internal::hingeOf(glm::mat3(world), along);
}

};  // namespace v3d::animation::constraint
