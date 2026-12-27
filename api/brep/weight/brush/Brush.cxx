/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Brush.h"

#include <api/type/Failure.h>

#include <cmath>
#include <expected>

namespace v3d::brep::weight::brush {

/**
 **/
std::expected<void, v3d::type::Failure> Brush::check() const {
    if (!std::isfinite(radius) || radius <= 0.0F) {
        return v3d::type::fail("the radius of a brush is a number above 0");
    }
    if (std::isnan(strength) || strength < 0.0F || strength > 1.0F) {
        return v3d::type::fail("the strength of a brush is from 0 to 1");
    }
    if (std::isnan(weight) || weight < 0.0F || weight > 1.0F) {
        return v3d::type::fail("the weight of a brush is from 0 to 1");
    }
    return {};
}

/**
 **/
float Brush::share(float distance) const noexcept {
    if (!(distance <= radius)) {
        return 0.0F;
    }
    const float part = distance / radius;
    switch (falloff) {
        case Falloff::Smooth: {
            const float left = 1.0F - (part * part);
            return left * left;
        }
        case Falloff::Linear:
            return 1.0F - part;
        case Falloff::Constant:
            break;
    }
    return 1.0F;
}

};  // namespace v3d::brep::weight::brush
