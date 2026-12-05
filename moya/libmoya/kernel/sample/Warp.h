/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Float.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cmath>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::sample {

/**
 * A point of the unit disk from one of the unit square, by Shirley and Chiu's concentric mapping.
 * It keeps areas in proportion and neighbouring points near each other, and the square's centre
 * is the disk's.
 **/
MOYA_KERNEL inline glm::vec2 concentric(const glm::vec2 & u) {
    const glm::vec2 centred = (u * 2.0F) - 1.0F;
    if (centred.x == 0.0F && centred.y == 0.0F) {
        return glm::vec2 { 0.0F };
    }
    float radius = 0.0F;
    float angle = 0.0F;
    if (std::fabs(centred.x) > std::fabs(centred.y)) {
        radius = centred.x;
        angle = kQuarterPi * (centred.y / centred.x);
    } else {
        radius = centred.y;
        angle = kHalfPi - (kQuarterPi * (centred.x / centred.y));
    }
    return glm::vec2 { radius * std::cos(angle), radius * std::sin(angle) };
}

/**
 * Two directions that make an orthonormal frame with a direction of unit length, z, by Duff and
 * others' construction. It has no branch but z's sign, and divides by no small number.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the two directions it gives
MOYA_KERNEL inline void basisAround(const glm::vec3 & z, glm::vec3 & x, glm::vec3 & y) {
    const float sign = copySign(1.0F, z.z);
    const float inverse = -1.0F / (sign + z.z);
    const float skew = z.x * z.y * inverse;
    x = glm::vec3 { 1.0F + (sign * z.x * z.x * inverse), sign * skew, -sign * z.x };
    y = glm::vec3 { skew, sign + (z.y * z.y * inverse), -z.y };
}

};  // namespace v3d::moya::kernel::sample
