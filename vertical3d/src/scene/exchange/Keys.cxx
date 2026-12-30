/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Keys.h"

#include <api/animation/Curve.h>
#include <api/interchange/Channel.h>
#include <api/type/Checked.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace v3d::editor::scene::exchange {

namespace {

/**
 * Whether curves are keyed on the same frames.
 **/
bool sameFrames(const Moving& moving) {
    const std::vector<v3d::animation::Curve::Key>& reference = moving.front().second->keys();
    return std::ranges::all_of(moving, [&reference](const auto& each) {
        const std::vector<v3d::animation::Curve::Key>& keys = each.second->keys();
        return keys.size() == reference.size() && std::ranges::equal(keys, reference, [](const auto& one, const auto& other) {
            return std::fabs(one.frame - other.frame) < v3d::animation::Curve::SAME_FRAME;
        });
    });
}

};  // namespace

/**
 **/
std::optional<interchange::Channel::Interpolation> interpolationOf(const Moving& moving) {
    using Interpolation = v3d::animation::Curve::Interpolation;
    if (!sameFrames(moving)) {
        return std::nullopt;
    }
    std::size_t steps = 0;
    std::size_t cubics = 0;
    std::size_t segments = 0;
    for (const auto& [path, curve] : moving) {
        const std::vector<v3d::animation::Curve::Key>& keys = curve->keys();
        for (std::size_t key = 0; key + 1 < keys.size(); key++) {
            segments++;
            steps += keys[key].interpolation == Interpolation::Step ? 1U : 0U;
            cubics += keys[key].interpolation == Interpolation::Bezier ? 1U : 0U;
        }
    }
    if (steps == segments) {
        return interchange::Channel::Interpolation::Step;
    }
    if (steps > 0) {
        return std::nullopt;
    }
    if (cubics > 0) {
        return interchange::Channel::Interpolation::CubicSpline;
    }
    return interchange::Channel::Interpolation::Linear;
}

/**
 **/
float slopeOf(const std::vector<v3d::animation::Curve::Key>& keys, std::size_t key, bool arriving) {
    if ((arriving && key == 0) || (!arriving && key + 1 >= keys.size())) {
        return 0.0F;
    }
    // the segment the slope belongs to
    const std::size_t from = arriving ? key - 1 : key;
    switch (keys[from].interpolation) {
        case v3d::animation::Curve::Interpolation::Bezier:
            return arriving ? keys[key].in : keys[key].out;
        case v3d::animation::Curve::Interpolation::Linear:
            return (keys[from + 1].value - keys[from].value) / (keys[from + 1].frame - keys[from].frame);
        case v3d::animation::Curve::Interpolation::Step:
            break;
    }
    return 0.0F;
}

/**
 **/
v3d::animation::Curve::Key keyOf(interchange::Channel::Interpolation interpolation, v3d::animation::Curve::Key made, bool sloped, float rate) {
    made.automatic = false;
    if (interpolation == interchange::Channel::Interpolation::CubicSpline) {
        made.interpolation = v3d::animation::Curve::Interpolation::Bezier;
        made.automatic = !sloped;
        made.in /= rate;
        made.out /= rate;
        return made;
    }
    made.interpolation = interpolation == interchange::Channel::Interpolation::Step ?
        v3d::animation::Curve::Interpolation::Step : v3d::animation::Curve::Interpolation::Linear;
    made.in = 0.0F;
    made.out = 0.0F;
    return made;
}

/**
 **/
std::vector<float> framesOver(float first, float last) {
    std::vector<float> frames{ first };
    // the whole frames strictly between the first key and the last
    constexpr v3d::type::Range<std::int32_t> FRAMES{ .minimum = std::numeric_limits<std::int32_t>::min(),
        .maximum = std::numeric_limits<std::int32_t>::max() };
    const std::optional<std::int32_t> from = v3d::type::toInteger(std::floor(first) + 1.0F, FRAMES);
    const std::optional<std::int32_t> to = v3d::type::toInteger(std::ceil(last) - 1.0F, FRAMES);
    if (from && to) {
        for (std::int32_t frame = *from; frame <= *to; frame++) {
            frames.push_back(static_cast<float>(frame));
        }
    }
    if (last - first >= v3d::animation::Curve::SAME_FRAME) {
        frames.push_back(last);
    }
    return frames;
}

};  // namespace v3d::editor::scene::exchange
