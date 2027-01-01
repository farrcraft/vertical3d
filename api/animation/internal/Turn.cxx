/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turn.h"

#include <cmath>
#include <limits>
#include <optional>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

#include "Numbers.h"

namespace v3d::animation::internal {

namespace {

/**
 * A pole whose angle to the target has a smaller sine than this is taken to be in line with it.
 **/
constexpr float PARALLEL = 1e-4F;

/**
 * Two directions whose angle has a smaller sine than this, and that point apart, are taken to be
 * half a circle apart.
 **/
constexpr float OPPOSITE = 1e-5F;

/**
 * An axis whose angle to a chain has a smaller sine than this is too near it to bend about.
 **/
constexpr float TOO_NEAR = 0.4F;

};  // namespace

glm::vec3 squareTo(const glm::vec3& direction) {
    const glm::vec3 other = std::abs(direction.x) < std::abs(direction.y) ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
    return glm::normalize(glm::cross(direction, other));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - from, then onto, then what to turn about
glm::quat shortestTurn(const glm::vec3& from, const glm::vec3& onto, const glm::vec3& axis, float weight) {
    const glm::vec3 about = glm::cross(from, onto);
    const float sine = glm::length(about);
    const float cosine = glm::dot(from, onto);
    const float angle = std::atan2(sine, cosine);
    if (cosine < 0.0F) {
        // rounding leaves the cross product of two opposite directions no longer square to them
        const glm::vec3 square = about - (from * glm::dot(from, about));
        return glm::angleAxis(angle * weight, sine > OPPOSITE ? glm::normalize(square) : axis);
    }
    return glm::angleAxis(angle * weight, sine > std::numeric_limits<float>::epsilon() ? about / sine : axis);
}

glm::vec3 hingeOf(const glm::mat3& axes, const glm::vec3& along) {
    for (const glm::vec3& own : { axes[0], axes[1] }) {
        const glm::vec3 about = glm::cross(own, along);
        const float size = glm::length(about);
        if (hasLength(size) && size > TOO_NEAR * glm::length(own)) {
            return about / size;
        }
    }
    return squareTo(along);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - as shortestTurn() takes them
glm::quat swing(const glm::vec3& from, const glm::vec3& onto, const glm::vec3& axis, const std::optional<glm::vec3>& towards, float weight) {
    if (towards.has_value()) {
        const glm::vec3 aside = *towards - (onto * glm::dot(onto, *towards));
        const float size = glm::length(aside);
        if (hasLength(size) && size > PARALLEL * glm::length(*towards)) {
            const glm::vec3 side = glm::cross(from, axis);
            const glm::vec3 wanted = aside / size;
            const glm::mat3 now(from, side, glm::cross(from, side));
            const glm::mat3 then(onto, wanted, glm::cross(onto, wanted));
            const glm::quat whole = glm::normalize(glm::quat_cast(then * glm::transpose(now)));
            return glm::slerp(glm::identity<glm::quat>(), whole, weight);
        }
    }
    return shortestTurn(from, onto, axis, weight);
}

glm::mat4 turned(const glm::mat4& world, const glm::quat& turn) {
    glm::mat4 result = glm::mat4_cast(turn) * world;
    result[3] = world[3];
    return result;
}

glm::quat turnOf(const glm::vec3& vector) {
    const float angle = glm::length(vector);
    return angle > std::numeric_limits<float>::min() ? glm::angleAxis(angle, vector / angle) : glm::identity<glm::quat>();
}

glm::vec3 vectorOf(const glm::quat& turn) {
    const glm::vec3 about = glm::vec3(turn.x, turn.y, turn.z) * (turn.w < 0.0F ? -1.0F : 1.0F);
    const float sine = glm::length(about);
    return sine > std::numeric_limits<float>::min() ? about * (2.0F * std::atan2(sine, std::abs(turn.w)) / sine) : glm::vec3(0.0F);
}

};  // namespace v3d::animation::internal
