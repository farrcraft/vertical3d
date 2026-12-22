/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Chain.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace v3d::animation::internal {

namespace {

/**
 * The angle of a triangle from the products of its sides that give its half angle's sine and
 * cosine. It stays exact where the triangle is nearly flat, and a triangle that cannot close gives
 * a flat one.
 **/
float angleOf(float sine, float cosine) {
    return 2.0F * std::atan2(std::sqrt(std::max(sine, 0.0F)), std::sqrt(std::max(cosine, 0.0F)));
}

};  // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the lengths in order, then the distance
Chain Chain::bent(float first, float second, float distance) {
    const float reach = first + second;
    const float away = std::max(distance, reach * NEAREST);
    return { .away = angleOf((reach - away) * (second - first + away), (first - second + away) * (reach + away)),
        .back = angleOf((reach - away) * (reach + away), (away - first + second) * (away + first - second)) };
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then what holds it back
float Chain::softened(float distance, float reach, float softness) {
    const float soft = std::isfinite(softness) ? std::clamp(softness, 0.0F, 1.0F) * reach : 0.0F;
    if (distance <= reach - soft) {
        return distance;
    }
    if (distance >= reach + soft) {
        return reach;
    }
    // a parabola that leaves the distance and meets the reach without a corner
    const float left = (reach + soft - distance) / (2.0F * soft);
    return reach - (left * left * soft);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the length, the distance, what is allowed
float Chain::growth(float length, float distance, bool compress, bool stretch, float weight) {
    const bool allowed = distance < length ? compress : stretch;
    if (!allowed || length <= std::numeric_limits<float>::min()) {
        return 1.0F;
    }
    return std::lerp(1.0F, distance / length, weight);
}

};  // namespace v3d::animation::internal
