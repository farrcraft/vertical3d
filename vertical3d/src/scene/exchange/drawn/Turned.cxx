/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turned.h"

#include <cmath>

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 **/
Turned Turned::of(const glm::mat3& matrix, const Turned* before) {
    constexpr float HALF_TURN = glm::pi<float>();
    const glm::vec2 x(matrix[0]);
    const glm::vec2 y(matrix[1]);
    Turned made{ .position = glm::vec2(matrix[2]), .angle = before != nullptr ? before->angle : 0.0F, .scale = glm::vec2(glm::length(x), 0.0F) };
    if (made.scale.x > 0.0F) {
        made.angle = std::atan2(x.y, x.x);
    } else if (glm::length(y) > 0.0F) {
        made.angle = std::atan2(-y.x, y.y);
    }
    made.scale.y = glm::dot(y, glm::vec2(-std::sin(made.angle), std::cos(made.angle)));
    if (before != nullptr) {
        const float halves = std::round((before->angle - made.angle) / HALF_TURN);
        made.angle += halves * HALF_TURN;
        if (std::fmod(halves, 2.0F) != 0.0F) {
            made.scale = -made.scale;
        }
    }
    return made;
}

/**
 **/
glm::mat3 Turned::matrix() const {
    const glm::vec3 along(std::cos(angle), std::sin(angle), 0.0F);
    return { along * scale.x, glm::vec3(-along.y, along.x, 0.0F) * scale.y, glm::vec3(position, 1.0F) };
}

};  // namespace v3d::editor::scene::exchange::drawn
