/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transform.h"

#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Placed.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <glm/common.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::constraint {

namespace {

/**
 * Three numbers in a row, each replaced by another when it is not finite.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which numbers, then what replaces them
glm::vec3 threeAt(const std::vector<float>& numbers, std::size_t first, float other) {
    return { internal::finiteOr(numbers[first], other), internal::finiteOr(numbers[first + 1], other), internal::finiteOr(numbers[first + 2], other) };
}

/**
 * Three weights in a row, each times the weight of the whole constraint.
 **/
glm::vec3 weightsAt(const Values& values, std::size_t first) {
    const std::vector<float>& numbers = values.numbers;
    return glm::vec3(internal::held(numbers[first]), internal::held(numbers[first + 1]), internal::held(numbers[first + 2])) * values.weight();
}

/**
 * Four numbers in a row as a turn. Clips mix each number alone, so their length is not kept.
 **/
glm::quat turnAt(const std::vector<float>& numbers, std::size_t first) {
    const glm::quat turn(numbers[first + 3], numbers[first], numbers[first + 1], numbers[first + 2]);
    const float length = glm::length(turn);
    return std::isfinite(length) && length > std::numeric_limits<float>::min() ? turn / length : glm::identity<glm::quat>();
}

/**
 * A turn as it is seen through a scale, whose negative axes mirror it.
 **/
glm::quat mirrored(const glm::quat& turn, const glm::vec3& scale) {
    const glm::vec3 side(std::copysign(1.0F, scale.x), std::copysign(1.0F, scale.y), std::copysign(1.0F, scale.z));
    return { turn.w, turn.x * side.y * side.z, turn.y * side.x * side.z, turn.z * side.x * side.y };
}

/**
 * How a joint's place changed since a reference. The turn is made in the space the places are in.
 **/
Pose::Joint changeOf(const Pose::Joint& place, const Pose::Joint& reference) {
    return { .translation = place.translation - reference.translation,
        .rotation = glm::normalize(place.rotation * glm::conjugate(reference.rotation)),
        .scale = glm::vec3(internal::growth(place.scale.x, reference.scale.x), internal::growth(place.scale.y, reference.scale.y),
            internal::growth(place.scale.z, reference.scale.z)) };
}

};  // namespace

Transform::Transform(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Transform::Settings& Transform::settings() const noexcept {
    return settings_;
}

Constraint Transform::constraintOf(const Settings& settings) {
    const Pose::Joint& offset = settings.offset;
    return { .name = settings.name,
        .reads = { settings.target },
        .writes = settings.joints,
        .numbers = { settings.weight, settings.translation.x, settings.translation.y, settings.translation.z, settings.rotation,
            settings.scale.x, settings.scale.y, settings.scale.z, offset.translation.x, offset.translation.y, offset.translation.z,
            offset.rotation.x, offset.rotation.y, offset.rotation.z, offset.rotation.w, offset.scale.x, offset.scale.y, offset.scale.z },
        .switches = { settings.on, settings.add } };
}

Pose::Joint Transform::placeOf(const Solved& pose, std::uint16_t joint, Space space) {
    return internal::Placed(pose, joint, space).place();
}

Pose::Joint Transform::followed(const Values& values, const Solved& pose) const {
    const internal::Placed target(pose, settings_.target, settings_.from);
    const glm::vec3 offset = threeAt(values.numbers, OFFSET_TRANSLATION, 0.0F);
    const glm::quat turn = mirrored(turnAt(values.numbers, OFFSET_ROTATION), target.place().scale);
    return { .translation = glm::vec3(target.matrix() * glm::vec4(offset, 1.0F)),
        .rotation = glm::normalize(target.place().rotation * turn),
        .scale = target.place().scale * threeAt(values.numbers, OFFSET_SCALE, 1.0F) };
}

void Transform::solve(const Values& values, const Subject& /*subject*/, Solved* pose) const {
    const bool add = values.switches[ADD];
    const glm::vec3 translation = weightsAt(values, TRANSLATION);
    const float rotation = internal::held(values.numbers[ROTATION]) * values.weight();
    const glm::vec3 scale = weightsAt(values, SCALE);
    // read once, so that every joint follows one place
    const Pose::Joint wanted = followed(values, *pose);
    const Pose::Joint change = changeOf(wanted, settings_.rest);
    for (const std::uint16_t joint : settings_.joints) {
        const internal::Placed placed(*pose, joint, settings_.to);
        Pose::Joint place = placed.place();
        if (add) {
            place.translation += change.translation * translation;
            const glm::quat turn = glm::slerp(glm::identity<glm::quat>(), change.rotation, rotation);
            place.rotation = glm::normalize(turn * place.rotation);
            place.scale *= glm::mix(glm::vec3(1.0F), change.scale, scale);
        } else {
            place.translation = glm::mix(place.translation, wanted.translation, translation);
            place.rotation = glm::normalize(glm::slerp(place.rotation, wanted.rotation, rotation));
            place.scale = glm::mix(place.scale, wanted.scale, scale);
        }
        placed.put(place, pose);
    }
}

};  // namespace v3d::animation::constraint
