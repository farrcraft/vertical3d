/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <vector>

#include "Segment.h"

namespace v3d::animation::internal {

/**
 * How many values a key holds.
 **/
inline std::size_t perKey(Channel::Interpolation interpolation) {
    return interpolation == Channel::Interpolation::CubicSpline ? 3 : 1;
}

/**
 * The key at or before a time and how far on to the next. Before the first key, after the
 * last, or at a time that is not finite, the span is zero and the key is held.
 *
 * @param times at least one, rising
 * @param time the time to find
 **/
inline Segment locate(const std::vector<float>& times, float time) {
    if (!std::isfinite(time) || time <= times.front()) {
        return {};
    }
    if (time >= times.back()) {
        return { .key = times.size() - 1, .u = 0.0F, .span = 0.0F };
    }
    const std::size_t key = static_cast<std::size_t>(std::distance(times.begin(), std::upper_bound(times.begin(), times.end(), time))) - 1;
    const float span = times[key + 1] - times[key];
    return { .key = key, .u = span > 0.0F ? (time - times[key]) / span : 0.0F, .span = span };
}

/**
 * Hermite between two values, as glTF's cubic spline defines it: the tangents are scaled by
 * the time between the keys.
 **/
template <typename T>
T hermite(const T& from, const T& out, const T& in, const T& to, const Segment& segment) {
    const float u = segment.u;
    const float u2 = u * u;
    const float u3 = u2 * u;
    const float fromWeight = (2.0F * u3) - (3.0F * u2) + 1.0F;
    const float outWeight = u3 - (2.0F * u2) + u;
    const float toWeight = (-2.0F * u3) + (3.0F * u2);
    const float inWeight = u3 - u2;
    return (fromWeight * from) + ((outWeight * segment.span) * out) + (toWeight * to) + ((inWeight * segment.span) * in);
}

};  // namespace v3d::animation::internal
