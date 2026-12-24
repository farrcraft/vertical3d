/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transform.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/internal/Compose.h>
#include <api/animation/rig/internal/Mix.h>
#include <api/animation/rig/internal/Placed.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/common.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::constraint {

namespace {

/**
 * Two numbers in a row, each replaced by another when it is not finite.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which numbers, then what replaces them
glm::vec2 twoAt(const std::vector<float>& numbers, std::size_t first, float other) {
    return { animation::internal::finiteOr(numbers[first], other), animation::internal::finiteOr(numbers[first + 1], other) };
}

/**
 * Two weights in a row, each times the weight of the whole constraint.
 **/
glm::vec2 weightsAt(const animation::constraint::Values& values, std::size_t first) {
    return glm::vec2(animation::internal::held(values.numbers[first]), animation::internal::held(values.numbers[first + 1])) * values.weight();
}

/**
 * Two angles as the fewest turns each.
 **/
glm::vec2 shortest(const glm::vec2& angles) {
    return { animation::internal::shortest(angles.x), animation::internal::shortest(angles.y) };
}

};  // namespace

Transform::Transform(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
}

const Transform::Settings& Transform::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint Transform::constraintOf(const Settings& settings) {
    const Pose::Joint& offset = settings.offset;
    return { .name = settings.name,
        .reads = { settings.target },
        .writes = settings.joints,
        .numbers = { settings.weight, settings.translation.x, settings.translation.y, settings.rotation, settings.scale.x, settings.scale.y,
            settings.shear, offset.translation.x, offset.translation.y, offset.rotation, offset.scale.x, offset.scale.y, offset.shear.x,
            offset.shear.y },
        .switches = { settings.on, settings.add } };
}

Pose::Joint Transform::placeOf(const Solved& pose, std::uint16_t joint, animation::constraint::Space space) {
    return internal::placeOf(pose, joint, space);
}

Pose::Joint Transform::followed(const animation::constraint::Values& values, const Solved& pose) const {
    const std::vector<float>& numbers = values.numbers;
    Pose::Joint place = internal::placeOf(pose, settings_.target, settings_.from);
    const glm::mat3 target = internal::compose(place, nullptr);
    // a mirrored target turns and shears the other way
    const float side = place.scale.x * place.scale.y < 0.0F ? -1.0F : 1.0F;
    place.translation = glm::vec2(target * glm::vec3(twoAt(numbers, OFFSET_TRANSLATION, 0.0F), 1.0F));
    place.rotation += animation::internal::finiteOr(numbers[OFFSET_ROTATION], 0.0F) * side;
    place.scale *= twoAt(numbers, OFFSET_SCALE, 1.0F);
    place.shear += twoAt(numbers, OFFSET_SHEAR, 0.0F) * side;
    return place;
}

void Transform::solve(const animation::constraint::Values& values, const Subject& /*subject*/, Solved* pose) const {
    const bool add = values.switches[ADD];
    const glm::vec2 translation = weightsAt(values, TRANSLATION);
    const float rotation = animation::internal::held(values.numbers[ROTATION]) * values.weight();
    const glm::vec2 scale = weightsAt(values, SCALE);
    const float shear = animation::internal::held(values.numbers[SHEAR]) * values.weight();
    // read once, so that every joint follows one place
    const Pose::Joint wanted = followed(values, *pose);
    Pose::Joint change = internal::difference(wanted, settings_.rest);
    if (settings_.from == animation::constraint::Space::World) {
        // an angle in the rig's space does not count whole turns
        change.rotation = animation::internal::shortest(change.rotation);
    }
    for (const std::uint16_t joint : settings_.joints) {
        Pose::Joint place = internal::placeOf(*pose, joint, settings_.to);
        if (add) {
            place.translation += change.translation * translation;
            place.rotation += change.rotation * rotation;
            place.scale *= glm::mix(glm::vec2(1.0F), change.scale, scale);
            place.shear += change.shear * shear;
        } else {
            place.translation = glm::mix(place.translation, wanted.translation, translation);
            place.rotation += animation::internal::shortest(wanted.rotation - place.rotation) * rotation;
            place.scale = glm::mix(place.scale, wanted.scale, scale);
            place.shear += shortest(wanted.shear - place.shear) * shear;
        }
        internal::put(place, joint, settings_.to, pose);
    }
}

};  // namespace v3d::animation::rig::constraint
