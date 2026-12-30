/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Channels.h"

#include <api/animation/Channel.h>
#include <api/animation/Curve.h>
#include <api/animation/rig/Clip.h>
#include <api/interchange/Channel.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/Keys.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/Scene.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include "Measured.h"

#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

namespace rig = v3d::animation::rig;

v3d::interchange::Channel::Interpolation interpolationOf(v3d::animation::Channel::Interpolation interpolation) {
    switch (interpolation) {
        case v3d::animation::Channel::Interpolation::Step:
            return v3d::interchange::Channel::Interpolation::Step;
        case v3d::animation::Channel::Interpolation::Linear:
            return v3d::interchange::Channel::Interpolation::Linear;
        case v3d::animation::Channel::Interpolation::CubicSpline:
            return v3d::interchange::Channel::Interpolation::CubicSpline;
    }
    return v3d::interchange::Channel::Interpolation::Linear;
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> addKeys(const rig::Clip::JointChannel& channel, const item::flat::Placement& rest, float rate, Curves* curves) {
    const Measured measured = Measured::from(rest, channel.path);
    const bool cubic = channel.keys.interpolation == v3d::animation::Channel::Interpolation::CubicSpline;
    const std::size_t each = cubic ? 3 : 1;
    std::array<std::vector<v3d::animation::Curve::Key>, 2> keys;
    for (std::size_t index = 0; index < channel.keys.times.size() && (index + 1) * each <= channel.keys.values.size(); index++) {
        const float frame = channel.keys.times[index] * rate;
        if (!std::isfinite(frame) || (!keys[0].empty() && frame - keys[0].back().frame < v3d::animation::Curve::SAME_FRAME)) {
            continue;
        }
        const glm::vec2* const at = &channel.keys.values[index * each];
        const glm::vec2 value = (at[cubic ? 1 : 0] * measured.scale) - measured.offset;
        const glm::vec2 in = cubic ? at[0] * measured.scale : glm::vec2(0.0F);
        const glm::vec2 out = cubic ? at[2] * measured.scale : glm::vec2(0.0F);
        for (std::size_t part = 0; part < measured.paths.size(); part++) {
            const auto axis = static_cast<glm::length_t>(part);
            v3d::animation::Curve::Key read;
            read.frame = frame;
            read.value = value[axis];
            read.in = in[axis];
            read.out = out[axis];
            keys[part].push_back(keyOf(interpolationOf(channel.keys.interpolation), read, cubic, rate));
        }
    }
    if (keys[0].empty()) {
        return {};
    }
    for (std::size_t part = 0; part < measured.paths.size(); part++) {
        if (auto valid = v3d::animation::Curve::validate(keys[part]); !valid) {
            return valid;
        }
    }
    for (std::size_t part = 0; part < measured.paths.size(); part++) {
        (*curves)[measured.paths[part]] = v3d::animation::Curve(keys[part]);
    }
    return {};
}

/**
 **/
std::vector<std::string> unkeyed(const rig::Clip& clip) {
    const std::array<std::pair<bool, const char*>, 8> kinds{ {
        { !clip.inherits.empty(), "what joints inherit" },
        { !clip.colours.empty(), "the colours of slots" },
        { !clip.attachments.empty(), "what slots show" },
        { !clip.deforms.empty(), "the shapes of meshes" },
        { !clip.sequences.empty(), "sequences of images" },
        { !clip.order.times.empty(), "the draw order" },
        { !clip.events.empty(), "events" },
        { !clip.constraints.numbers.empty() || !clip.constraints.switches.empty() || !clip.constraints.resets.empty(), "constraints" },
    } };
    std::vector<std::string> said;
    for (const auto& [keyed, kind] : kinds) {
        if (keyed) {
            said.emplace_back(kind);
        }
    }
    return said;
}

};  // namespace v3d::editor::scene::exchange::cutout
