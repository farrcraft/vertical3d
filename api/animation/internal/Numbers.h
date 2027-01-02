/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include <glm/gtc/constants.hpp>

namespace v3d::animation::internal {

/**
 * A weight held between 0 and 1, and 0 for one that is not finite.
 **/
inline float held(float weight) {
    return std::isfinite(weight) ? std::clamp(weight, 0.0F, 1.0F) : 0.0F;
}

/**
 * A number, or another in place of one that is not finite.
 **/
inline float finiteOr(float number, float other) {
    return std::isfinite(number) ? number : other;
}

/**
 * Whether a length is finite and long enough to divide by.
 **/
inline bool hasLength(float length) {
    return std::isfinite(length) && length > std::numeric_limits<float>::min();
}

/**
 * An angle by the fewest turns, from minus half a circle to half a circle.
 **/
inline float shortest(float angle) {
    return std::remainder(angle, glm::two_pi<float>());
}

/**
 * The factor a scale grew by, or 1 from a scale of 0.
 **/
inline float growth(float scale, float reference) {
    return reference == 0.0F ? 1.0F : scale / reference;
}

};  // namespace v3d::animation::internal
