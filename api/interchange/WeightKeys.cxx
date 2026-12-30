/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WeightKeys.h"

#include <api/interchange/Channel.h>
#include <api/interchange/internal/Span.h>

#include <cstddef>
#include <vector>

namespace v3d::interchange {

bool fits(const WeightKeys& keys, std::size_t targets) {
    const std::size_t count = keys.times.size() * targets;
    const bool cubic = keys.interpolation == Channel::Interpolation::CubicSpline;
    return count > 0 && keys.values.size() == count && (!cubic || (keys.inTangents.size() == count && keys.outTangents.size() == count));
}

std::vector<float> sample(const WeightKeys& keys, float time) {
    const std::size_t targets = keys.times.empty() ? 0 : keys.values.size() / keys.times.size();
    if (!fits(keys, targets)) {
        return {};
    }
    std::vector<float> weights(targets, 0.0F);
    const internal::Span span = internal::spanAt(keys.times, time);
    for (std::size_t target = 0; target < targets; target++) {
        const std::size_t before = (span.before * targets) + target;
        const std::size_t after = (span.after * targets) + target;
        const float from = keys.values[before];
        const float to = keys.values[after];
        switch (keys.interpolation) {
            case Channel::Interpolation::Step:
                weights[target] = from;
                break;
            case Channel::Interpolation::Linear:
                weights[target] = from + ((to - from) * span.along);
                break;
            case Channel::Interpolation::CubicSpline:
                weights[target] = internal::hermite(span, from, keys.outTangents[before], to, keys.inTangents[after]);
                break;
        }
    }
    return weights;
}

};  // namespace v3d::interchange
