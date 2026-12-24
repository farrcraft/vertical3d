/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Motion.h"

#include <api/interchange/Channel.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>

#include <cstddef>
#include <utility>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal::skel {

Motion::Motion(const Scene& scene) : scene_(scene) {
    for (std::size_t index = 0; index < scene.channels.size(); index++) {
        const Channel& channel = scene.channels[index];
        if (!channel.times.empty() && channel.values.size() >= channel.times.size()) {
            channels_.try_emplace(std::pair(channel.node, channel.path), index);
        }
    }
}

const Channel* Motion::channelOf(std::size_t node, Channel::Path path) const {
    const auto found = channels_.find(std::pair(node, path));
    return found == channels_.end() ? nullptr : &scene_.channels[found->second];
}

bool Motion::keyed(std::size_t node) const {
    return channelOf(node, Channel::Path::Translation) != nullptr || channelOf(node, Channel::Path::Rotation) != nullptr ||
        channelOf(node, Channel::Path::Scale) != nullptr;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
v3d::type::Transform Motion::placementAt(std::size_t node, float seconds) const {
    v3d::type::Transform placement = scene_.nodes[node].placement;
    if (const Channel* const moved = channelOf(node, Channel::Path::Translation)) {
        placement.position = glm::vec3(sample(*moved, seconds));
    }
    if (const Channel* const turned = channelOf(node, Channel::Path::Rotation)) {
        const glm::vec4 value = sample(*turned, seconds);
        placement.rotation = glm::quat(value.w, value.x, value.y, value.z);
    }
    if (const Channel* const scaled = channelOf(node, Channel::Path::Scale)) {
        placement.scale = glm::vec3(sample(*scaled, seconds));
    }
    return placement;
}

};  // namespace v3d::interchange::usd::internal::skel
