/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Path.h"

#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Laid.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/internal/Placed.h>
#include <api/animation/internal/Turn.h>
#include <api/curve/Basis.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Measured.h>
#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::constraint {

Path::Path(const Settings& settings) :
    Solver(constraintOf(settings)),
    settings_(settings) {
    if (curve::validate(settings.curve).has_value()) {
        shape_ = curve::toBasis(settings.curve, curve::Measured::SPLIT);
    }
}

std::expected<curve::Curve, v3d::type::Failure> Path::through(std::span<const glm::vec3> points, bool closed) {
    constexpr std::size_t PER_POINT = 3;
    if (points.size() % PER_POINT != 0) {
        return v3d::type::fail("a path's points are not a handle, a point and a handle each");
    }
    curve::Bezier shape;
    for (std::size_t at = 0; at < points.size(); at += PER_POINT) {
        shape.points.push_back({ .position = points[at + 1], .left = points[at], .right = points[at + 2],
            .leftType = curve::Handle::Free, .rightType = curve::Handle::Free });
    }
    curve::Curve made{ .shape = std::move(shape), .closed = closed };
    if (const std::expected<void, v3d::type::Failure> valid = curve::validate(made); !valid) {
        return std::unexpected(valid.error());
    }
    return made;
}

const Path::Settings& Path::settings() const noexcept {
    return settings_;
}

Constraint Path::constraintOf(const Settings& settings) {
    return { .name = settings.name,
        .reads = { settings.target },
        .writes = settings.joints,
        .numbers = { settings.weight, settings.position, settings.spacing, settings.translation.x, settings.translation.y,
            settings.translation.z, settings.rotation },
        .switches = { settings.on } };
}

std::vector<float> Path::lengths(const Solved& pose) const {
    std::vector<float> each(settings_.joints.size(), 0.0F);
    for (std::size_t index = 0; index + 1 < each.size(); index++) {
        each[index] = glm::distance(glm::vec3(pose.world(settings_.joints[index])[3]), glm::vec3(pose.world(settings_.joints[index + 1])[3]));
    }
    return each;
}

void Path::solve(const Values& values, const Subject& /*subject*/, Solved* pose) const {
    if (!shape_.has_value()) {
        return;
    }
    curve::BasisCurve shape = *shape_;
    for (glm::vec3& point : shape.points) {
        point = glm::vec3(pose->world(settings_.target) * glm::vec4(point, 1.0F));
    }
    const curve::Measured measured(shape);
    if (!internal::Laid::possible(measured)) {
        return;
    }
    const internal::Laid laid{ .layout = settings_.layout, .position = values.numbers[POSITION], .spacing = values.numbers[SPACING] };
    const std::vector<curve::Measured::Place> places = laid.places(measured, lengths(*pose));

    // every joint is mixed from where it stood before the first of them moved
    std::vector<internal::Placed> stood;
    stood.reserve(settings_.joints.size());
    for (const std::uint16_t joint : settings_.joints) {
        stood.emplace_back(*pose, joint, Space::World);
    }
    const std::vector<float>& numbers = values.numbers;
    const glm::vec3 translation = glm::vec3(internal::held(numbers[TRANSLATION]), internal::held(numbers[TRANSLATION + 1]),
        internal::held(numbers[TRANSLATION + 2])) * values.weight();
    const float rotation = internal::held(numbers[ROTATION]) * values.weight();
    // each joint starts from the turn of the one before, so that joints along a curve do not twist
    glm::quat turn = glm::identity<glm::quat>();
    for (std::size_t index = 0; index < stood.size(); index++) {
        Pose::Joint place = stood[index].place();
        const glm::vec3 axis = turn * (glm::mat3(stood[index].matrix()) * settings_.axis);
        const float size = glm::length(axis);
        const glm::vec3& direction = places[index].direction;
        if (std::isfinite(size) && size > std::numeric_limits<float>::min() && glm::dot(direction, direction) > 0.0F) {
            const glm::vec3 from = axis / size;
            turn = glm::normalize(internal::shortestTurn(from, direction, internal::squareTo(from), 1.0F) * turn);
            place.rotation = glm::normalize(glm::slerp(place.rotation, turn * place.rotation, rotation));
        }
        place.translation = glm::mix(place.translation, places[index].position, translation);
        stood[index].put(place, pose);
    }
}

};  // namespace v3d::animation::constraint
