/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Span.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace v3d::interchange::internal {

Span spanAt(const std::vector<float>& times, float time) {
    if (time <= times.front()) {
        return {};
    }
    if (time >= times.back()) {
        return { .before = times.size() - 1, .after = times.size() - 1 };
    }
    const auto after = static_cast<std::size_t>(std::ranges::upper_bound(times, time) - times.begin());
    const float seconds = times[after] - times[after - 1];
    return { .before = after - 1, .after = after, .along = seconds > 0.0F ? (time - times[after - 1]) / seconds : 0.0F, .seconds = seconds };
}

};  // namespace v3d::interchange::internal
