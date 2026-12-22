/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turn.h"

#include <cmath>
#include <limits>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

glm::vec3 squareTo(const glm::vec3& direction) {
    const glm::vec3 other = std::abs(direction.x) < std::abs(direction.y) ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
    return glm::normalize(glm::cross(direction, other));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - from, then onto, then what to turn about
glm::quat shortestTurn(const glm::vec3& from, const glm::vec3& onto, const glm::vec3& axis, float weight) {
    const glm::vec3 about = glm::cross(from, onto);
    const float sine = glm::length(about);
    const float angle = std::atan2(sine, glm::dot(from, onto));
    if (sine > std::numeric_limits<float>::epsilon()) {
        return glm::angleAxis(angle * weight, about / sine);
    }
    return glm::angleAxis(angle * weight, axis);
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
