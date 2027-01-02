/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Channels.h"

#include <api/animation/Channel.h>
#include <api/animation/constraint/Keys.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Node.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Skeleton.h"

namespace v3d::interchange::constraint {

namespace {

using Joint = v3d::animation::Channel;

std::optional<Joint::Path> pathOf(Channel::Path path) {
    switch (path) {
        case Channel::Path::Translation:
            return Joint::Path::Translation;
        case Channel::Path::Rotation:
            return Joint::Path::Rotation;
        case Channel::Path::Scale:
            return Joint::Path::Scale;
        case Channel::Path::Yfov:
        case Channel::Path::Magnification:
        case Channel::Path::Clipping:
        case Channel::Path::Colour:
        case Channel::Path::Intensity:
        case Channel::Path::Cone:
            break;
    }
    return std::nullopt;
}

Channel::Path pathOf(Joint::Path path) {
    switch (path) {
        case Joint::Path::Rotation:
            return Channel::Path::Rotation;
        case Joint::Path::Scale:
            return Channel::Path::Scale;
        case Joint::Path::Translation:
            break;
    }
    return Channel::Path::Translation;
}

Joint::Interpolation interpolationOf(Channel::Interpolation interpolation) {
    switch (interpolation) {
        case Channel::Interpolation::Step:
            return Joint::Interpolation::Step;
        case Channel::Interpolation::CubicSpline:
            return Joint::Interpolation::CubicSpline;
        case Channel::Interpolation::Linear:
            break;
    }
    return Joint::Interpolation::Linear;
}

Channel::Interpolation interpolationOf(Joint::Interpolation interpolation) {
    switch (interpolation) {
        case Joint::Interpolation::Step:
            return Channel::Interpolation::Step;
        case Joint::Interpolation::CubicSpline:
            return Channel::Interpolation::CubicSpline;
        case Joint::Interpolation::Linear:
            break;
    }
    return Channel::Interpolation::Linear;
}

};  // namespace

std::set<std::size_t> moved(const std::vector<Node>& nodes, const std::vector<std::size_t>& joints) {
    const std::set<std::size_t> held(joints.begin(), joints.end());
    const auto jointAbove = [&nodes, &held](std::size_t joint) {
        std::optional<std::size_t> at = above(nodes, joint);
        while (at && !held.contains(*at)) {
            at = above(nodes, *at);
        }
        return at;
    };
    std::set<std::size_t> outside;
    const auto top = std::ranges::find_if(joints, [&jointAbove](std::size_t joint) { return !jointAbove(joint); });
    for (std::optional<std::size_t> at = top != joints.end() ? above(nodes, *top) : std::nullopt; at; at = above(nodes, *at)) {
        outside.insert(*at);
    }
    std::set<std::size_t> found = held;
    for (const std::size_t joint : joints) {
        for (std::optional<std::size_t> at = above(nodes, joint); at && !held.contains(*at) && !outside.contains(*at); at = above(nodes, *at)) {
            found.insert(*at);
        }
    }
    return found;
}

std::vector<Joint> jointChannels(const std::vector<Channel>& channels, const std::vector<std::size_t>& joints, const std::set<std::size_t>& kept) {
    std::vector<Joint> made;
    for (const Channel& channel : channels) {
        const std::optional<Joint::Path> path = pathOf(channel.path);
        const auto joint = std::ranges::find(joints, channel.node);
        if (!path || joint == joints.end() || !kept.contains(channel.node)) {
            continue;
        }
        Joint keys{ .joint = static_cast<std::uint16_t>(joint - joints.begin()), .path = *path, .interpolation = interpolationOf(channel.interpolation),
            .times = channel.times, .values = {} };
        if (channel.interpolation == Channel::Interpolation::CubicSpline) {
            const std::size_t count = std::min({ channel.values.size(), channel.inTangents.size(), channel.outTangents.size() });
            for (std::size_t key = 0; key < count; key++) {
                keys.values.insert(keys.values.end(), { channel.inTangents[key], channel.values[key], channel.outTangents[key] });
            }
        } else {
            keys.values = channel.values;
        }
        made.push_back(std::move(keys));
    }
    return made;
}

std::vector<Channel> nodeChannels(const std::vector<Joint>& channels, const std::vector<std::size_t>& joints) {
    std::vector<Channel> made;
    for (const Joint& channel : channels) {
        const bool cubic = channel.interpolation == Joint::Interpolation::CubicSpline;
        const std::size_t perKey = cubic ? 3 : 1;
        if (channel.joint >= joints.size() || channel.times.empty() || channel.values.size() != channel.times.size() * perKey) {
            continue;
        }
        Channel keys;
        keys.node = joints[channel.joint];
        keys.path = pathOf(channel.path);
        keys.interpolation = interpolationOf(channel.interpolation);
        keys.times = channel.times;
        // a translation and a scale use three numbers, and the fourth is zero
        const auto valueAt = [&channel](std::size_t index) {
            const glm::vec4& value = channel.values[index];
            return channel.path == Joint::Path::Rotation ? value : glm::vec4(glm::vec3(value), 0.0F);
        };
        for (std::size_t key = 0; key < channel.times.size(); key++) {
            if (cubic) {
                keys.inTangents.push_back(valueAt(key * 3));
                keys.values.push_back(valueAt((key * 3) + 1));
                keys.outTangents.push_back(valueAt((key * 3) + 2));
            } else {
                keys.values.push_back(valueAt(key));
            }
        }
        made.push_back(std::move(keys));
    }
    return made;
}

float lastKey(const std::vector<Joint>& channels, const v3d::animation::constraint::Keys& keys) {
    float last = 0.0F;
    const auto reach = [&last](const auto& tracks) {
        for (const auto& track : tracks) {
            last = track.times.empty() ? last : std::max(last, track.times.back());
        }
    };
    reach(channels);
    reach(keys.numbers);
    reach(keys.switches);
    return keys.resets.empty() ? last : std::max(last, keys.resets.back().time);
}

};  // namespace v3d::interchange::constraint
