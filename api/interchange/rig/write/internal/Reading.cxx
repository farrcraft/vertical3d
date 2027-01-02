/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reading.h"

#include <api/animation/Channel.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "Track.h"

namespace v3d::interchange::rig::write::internal {

using Interpolation = v3d::animation::Channel::Interpolation;

void Reading::leaveOut(const std::string& of, const std::string& why) const {
    notes->push_back(keys + " of " + of + " are left out, " + why);
}

void Reading::add(Track track) const {
    if (!finite(track.values)) {
        leaveOut(track.target.path, "since a value of them is not finite");
        return;
    }
    const auto same = std::ranges::find(*tracks, track.target, &Track::target);
    if (same != tracks->end()) {
        *same = std::move(track);
    } else {
        tracks->push_back(std::move(track));
    }
}

bool finite(const std::vector<float>& values) {
    return std::ranges::all_of(values, [](float value) { return std::isfinite(value); });
}

bool rising(const std::vector<float>& times) {
    if (times.empty() || times.front() < 0.0F || !finite(times)) {
        return false;
    }
    return std::ranges::adjacent_find(times, std::ranges::greater_equal{}) == times.end();
}

std::size_t perKey(Interpolation interpolation) {
    return interpolation == Interpolation::CubicSpline ? 3 : 1;
}

Track steps(Track::Target target, const std::vector<float>& times, bool whole) {
    return { .target = std::move(target), .interpolation = Interpolation::Step, .times = times, .whole = whole };
}

};  // namespace v3d::interchange::rig::write::internal
