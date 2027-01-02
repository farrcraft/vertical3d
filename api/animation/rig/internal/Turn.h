/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Joint.h>

#include <cmath>

#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::internal {

/**
 * The angle from the x axis to a direction, counter-clockwise.
 **/
inline float angleOf(const glm::vec2& direction) {
    return std::atan2(direction.y, direction.x);
}

/**
 * A joint turned where it stands.
 **/
inline glm::mat3 turned(const glm::mat3& world, float angle) {
    const glm::vec2 facing(std::cos(angle), std::sin(angle));
    const glm::mat2 linear = glm::mat2(facing, glm::vec2(-facing.y, facing.x)) * glm::mat2(world);
    return glm::mat3(glm::vec3(linear[0], 0.0F), glm::vec3(linear[1], 0.0F), world[2]);
}

/**
 * Whether a joint turns when its parent does.
 **/
inline bool followsTurn(Joint::Inherit inherit) {
    return inherit != Joint::Inherit::OnlyTranslation && inherit != Joint::Inherit::NoRotationOrReflection;
}

};  // namespace v3d::animation::rig::internal
