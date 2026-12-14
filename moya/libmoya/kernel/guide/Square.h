/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/Sobol.h>

#include <cmath>
#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::guide {

/** The index of a node that does not exist: a leaf's missing child, or a leaf with no field. **/
inline constexpr std::uint32_t kNoNode = 0xFFFFFFFFU;

/**
 * The quarters of a node's square. A quadrant's density over its node's square is its share of the
 * node's light times this.
 **/
inline constexpr float kQuarters = 4.0F;

/** The solid angle of the whole sphere, which the unit square of directions maps onto evenly. **/
inline constexpr float kSphere = 4.0F * kPi;

/**
 * The point of the unit square a direction maps to. The map is the cylinder's, which keeps area:
 * x is half of one more than the direction's z, and y is its angle about z, from the x axis, over
 * a whole turn. Each coordinate is held below one.
 **/
MOYA_KERNEL inline glm::vec2 squareOf(const glm::vec3 & direction) {
    const float cosine = std::fmin(std::fmax(direction.z, -1.0F), 1.0F);
    float turn = std::atan2(direction.y, direction.x) / kTwoPi;
    if (turn < 0.0F) {
        turn += 1.0F;
    }
    return glm::vec2 { std::fmin(0.5F * (cosine + 1.0F), sample::kOneMinusEpsilon), std::fmin(turn, sample::kOneMinusEpsilon) };
}

/** The direction a point of the unit square maps to, as squareOf() maps it back. **/
MOYA_KERNEL inline glm::vec3 directionOf(const glm::vec2 & square) {
    const float cosine = (2.0F * square.x) - 1.0F;
    const float sine = std::sqrt(std::fmax(0.0F, 1.0F - (cosine * cosine)));
    const float angle = kTwoPi * square.y;
    return glm::vec3 { sine * std::cos(angle), sine * std::sin(angle), cosine };
}

/**
 * The quadrant of a node that a point of its square falls in, and the point stretched over that
 * quadrant's square. Each coordinate stays in [0, 1).
 **/
MOYA_KERNEL inline std::uint32_t quadrantOf(glm::vec2 & square) {
    const std::uint32_t column = square.x < 0.5F ? 0U : 1U;
    const std::uint32_t row = square.y < 0.5F ? 0U : 1U;
    square.x = (2.0F * square.x) - static_cast<float>(column);
    square.y = (2.0F * square.y) - static_cast<float>(row);
    return column + (2U * row);
}

};  // namespace v3d::moya::kernel::guide
