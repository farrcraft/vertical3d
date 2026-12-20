/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Channel.h"

#include <algorithm>
#include <cstddef>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange {

namespace {

glm::quat quaternionOf(const glm::vec4& value) {
    return { value.w, value.x, value.y, value.z };
}

glm::vec4 unit(const glm::vec4& value) {
    const float length = glm::length(value);
    return length > 0.0F ? value / length : glm::vec4(0.0F, 0.0F, 0.0F, 1.0F);
}

};  // namespace

glm::vec4 sample(const Channel& channel, float time) {
    if (channel.times.empty() || channel.values.size() < channel.times.size()) {
        return glm::vec4(0.0F);
    }
    if (time <= channel.times.front()) {
        return channel.values.front();
    }
    if (time >= channel.times.back()) {
        return channel.values[channel.times.size() - 1];
    }
    const auto after = static_cast<std::size_t>(std::upper_bound(channel.times.begin(), channel.times.end(), time) - channel.times.begin());
    const std::size_t before = after - 1;
    const float span = channel.times[after] - channel.times[before];
    const float along = span > 0.0F ? (time - channel.times[before]) / span : 0.0F;
    const bool rotation = channel.path == Channel::Path::Rotation;
    const glm::vec4& from = channel.values[before];
    const glm::vec4& to = channel.values[after];
    switch (channel.interpolation) {
        case Channel::Interpolation::Step:
            return from;
        case Channel::Interpolation::Linear:
            if (rotation) {
                const glm::quat turned = glm::slerp(quaternionOf(from), quaternionOf(to), along);
                return { turned.x, turned.y, turned.z, turned.w };
            }
            return from + ((to - from) * along);
        case Channel::Interpolation::CubicSpline:
            break;
    }
    if (channel.outTangents.size() <= before || channel.inTangents.size() <= after) {
        return from;
    }
    const float squared = along * along;
    const float cubed = squared * along;
    const glm::vec4 value = (((2.0F * cubed) - (3.0F * squared) + 1.0F) * from) + ((cubed - (2.0F * squared) + along) * span * channel.outTangents[before]) +
        (((-2.0F * cubed) + (3.0F * squared)) * to) + ((cubed - squared) * span * channel.inTangents[after]);
    return rotation ? unit(value) : value;
}

};  // namespace v3d::interchange
