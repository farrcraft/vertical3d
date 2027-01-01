/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChainIk.h"

#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Chain.h>
#include <api/animation/internal/Fabrik.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Turn.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

namespace {

/**
 * An axis square to a direction, and as near to another as it can be, for a joint to turn half a
 * circle about.
 **/
glm::vec3 squared(const glm::vec3& axis, const glm::vec3& direction) {
    constexpr float TOO_NEAR = 0.4F;
    const glm::vec3 square = axis - (direction * glm::dot(axis, direction));
    const float size = glm::length(square);
    return size > TOO_NEAR ? square / size : internal::squareTo(direction);
}

};  // namespace

ChainIk::ChainIk(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const ChainIk::Settings& ChainIk::settings() const noexcept {
    return settings_;
}

Constraint ChainIk::constraintOf(const Settings& settings) {
    Constraint made{ .name = settings.name,
        .reads = { settings.target },
        .writes = settings.joints,
        .numbers = { settings.weight, settings.softness },
        .switches = { settings.on } };
    if (settings.pole.has_value()) {
        made.reads.push_back(*settings.pole);
    }
    return made;
}

void ChainIk::solve(const Values& values, const Subject& /*subject*/, Solved* pose) const {
    std::vector<std::uint16_t> joints;
    std::vector<glm::mat4> stood;
    std::vector<internal::Fabrik::Segment> segments;
    for (std::size_t index = 0; index < settings_.joints.size(); index++) {
        const glm::mat4& world = pose->world(settings_.joints[index]);
        const bool last = index + 1 == settings_.joints.size();
        const glm::vec3 along = last ? glm::mat3(world) * settings_.tip : glm::vec3(pose->world(settings_.joints[index + 1])[3]) - glm::vec3(world[3]);
        if (internal::hasLength(glm::length(along))) {
            joints.push_back(settings_.joints[index]);
            stood.push_back(world);
            segments.push_back({ .length = glm::length(glm::dvec3(along)), .direction = glm::normalize(glm::dvec3(along)) });
        }
    }
    if (joints.empty()) {
        return;
    }
    const glm::vec3 origin(stood.front()[3]);
    const glm::dvec3 wanted(glm::vec3(pose->world(settings_.target)[3]) - origin);
    const double distance = glm::length(wanted);
    if (!std::isfinite(distance)) {
        return;
    }

    // swing the whole chain onto the target, then bend it along that line
    internal::Fabrik chain(segments);
    const glm::dvec3 along = chain.along();
    const std::optional<glm::dvec3> leans = chain.side();
    const glm::vec3 from(along);
    const glm::vec3 axis = leans.has_value() ? glm::vec3(glm::cross(*leans, along)) : internal::hingeOf(glm::mat3(stood.front()), from);
    // a target on the chain's start gives no direction, so the chain folds where it stands
    const glm::dvec3 onto = distance > chain.reach() * internal::Chain::NEAREST ? wanted / distance : along;
    std::optional<glm::vec3> towards;
    if (settings_.pole.has_value()) {
        towards = glm::vec3(pose->world(*settings_.pole)[3]) - origin;
    }
    const glm::quat swung = internal::swing(from, glm::vec3(onto), axis, towards, 1.0F);
    chain.turn(glm::normalize(glm::dquat(swung)));
    chain.solve(onto, internal::Fabrik::softened(distance, chain.reach(), values.numbers[SOFTNESS]), glm::dvec3(swung * glm::cross(from, axis)));

    // turn each joint to its place, each from where the turns of those before it leave it
    const float weight = values.weight();
    glm::quat whole = glm::identity<glm::quat>();
    glm::quat part = whole;
    for (std::size_t index = 0; index < joints.size(); index++) {
        const glm::vec3 stands(segments[index].direction);
        const glm::vec3 goes(chain.segments()[index].direction);
        if (index == 0) {
            whole = glm::normalize(internal::shortestTurn(swung * stands, goes, squared(swung * axis, swung * stands), 1.0F) * swung);
            part = glm::slerp(glm::identity<glm::quat>(), whole, weight);
        } else {
            const glm::vec3 bent = glm::conjugate(whole) * goes;
            const glm::vec3 about = squared(axis, stands);
            whole = glm::normalize(whole * internal::shortestTurn(stands, bent, about, 1.0F));
            part = glm::normalize(part * internal::shortestTurn(stands, bent, about, weight));
        }
        glm::mat4 world = internal::turned(stood[index], part);
        world[3] = pose->world(joints[index])[3];
        pose->place(joints[index], world);
    }
}

};  // namespace v3d::animation::constraint
