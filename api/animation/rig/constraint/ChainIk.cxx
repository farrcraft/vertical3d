/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChainIk.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Chain.h>
#include <api/animation/internal/Fabrik.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/internal/Turn.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::constraint {

ChainIk::ChainIk(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const ChainIk::Settings& ChainIk::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint ChainIk::constraintOf(const Settings& settings) {
    return { .name = settings.name,
        .reads = { settings.target },
        .writes = settings.joints,
        .numbers = { settings.weight, settings.softness },
        .switches = { settings.on } };
}

void ChainIk::solve(const animation::constraint::Values& values, const Subject& /*subject*/, Solved* pose) const {
    using animation::internal::Fabrik;
    std::vector<std::uint16_t> joints;
    std::vector<glm::mat3> stood;
    std::vector<Fabrik::Segment> segments;
    for (std::size_t index = 0; index < settings_.joints.size(); index++) {
        const glm::mat3& world = pose->world(settings_.joints[index]);
        const bool last = index + 1 == settings_.joints.size();
        const glm::vec2 along = last ? glm::vec2(world[0]) * settings_.length : glm::vec2(pose->world(settings_.joints[index + 1])[2]) - glm::vec2(world[2]);
        if (animation::internal::hasLength(glm::length(along))) {
            joints.push_back(settings_.joints[index]);
            stood.push_back(world);
            const glm::dvec3 flat(along, 0.0);
            segments.push_back({ .length = glm::length(flat), .direction = glm::normalize(flat) });
        }
    }
    if (joints.empty()) {
        return;
    }
    const glm::dvec3 wanted(glm::vec2(pose->world(settings_.target)[2]) - glm::vec2(stood.front()[2]), 0.0);
    const double distance = glm::length(wanted);
    if (!std::isfinite(distance)) {
        return;
    }

    // swing the whole chain onto the target, then bend it along that line
    const glm::dvec3 upright(0.0, 0.0, 1.0);
    Fabrik chain(segments);
    const glm::dvec3 along = chain.along();
    const bool mirrored = glm::determinant(glm::mat2(pose->above(joints.front()))) < 0.0F;
    const glm::dvec3 side = chain.side().value_or(glm::cross(along, mirrored ? -upright : upright));
    // a target on the chain's start gives no direction, so the chain folds where it stands
    const glm::dvec3 onto = distance > chain.reach() * animation::internal::Chain::NEAREST ? wanted / distance : along;
    const double swing = std::atan2(glm::dot(upright, glm::cross(along, onto)), glm::dot(along, onto));
    const glm::dquat swung = glm::angleAxis(swing, upright);
    chain.turn(swung);
    chain.solve(onto, Fabrik::softened(distance, chain.reach(), values.numbers[SOFTNESS]), swung * side);

    // turn each joint to its place, each from where the turns of those before it leave it
    const float weight = values.weight();
    auto turn = static_cast<float>(swing);
    for (std::size_t index = 0; index < joints.size(); index++) {
        if (index > 0 && !internal::followsTurn(pose->local(joints[index]).inherit)) {
            turn = 0.0F;
        }
        const float wantedAngle = internal::angleOf(glm::vec2(chain.segments()[index].direction));
        turn += animation::internal::shortest(wantedAngle - internal::angleOf(glm::vec2(segments[index].direction)) - turn);
        glm::mat3 world = internal::turned(stood[index], turn * weight);
        world[2] = pose->world(joints[index])[2];
        pose->place(joints[index], world);
    }
}

};  // namespace v3d::animation::rig::constraint
