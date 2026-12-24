/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Channel.h"

#include <api/interchange/internal/Span.h>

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
    const internal::Span span = internal::spanAt(channel.times, time);
    const glm::vec4& from = channel.values[span.before];
    const glm::vec4& to = channel.values[span.after];
    if (span.before == span.after || channel.interpolation == Channel::Interpolation::Step) {
        return from;
    }
    const bool rotation = channel.path == Channel::Path::Rotation;
    if (channel.interpolation == Channel::Interpolation::Linear) {
        if (rotation) {
            const glm::quat turned = glm::slerp(quaternionOf(from), quaternionOf(to), span.along);
            return { turned.x, turned.y, turned.z, turned.w };
        }
        return from + ((to - from) * span.along);
    }
    if (channel.outTangents.size() <= span.before || channel.inTangents.size() <= span.after) {
        return from;
    }
    const glm::vec4 value = internal::hermite(span, from, channel.outTangents[span.before], to, channel.inTangents[span.after]);
    return rotation ? unit(value) : value;
}

};  // namespace v3d::interchange
