/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Animations.h"

#include <api/animation/Channel.h>
#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/rig/write/Document.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>

#include "Played.h"
#include "Track.h"

namespace v3d::interchange::rig::write::internal {

namespace {

std::string_view nameOf(v3d::animation::Channel::Interpolation interpolation) {
    switch (interpolation) {
        case v3d::animation::Channel::Interpolation::Step:
            return "STEP";
        case v3d::animation::Channel::Interpolation::CubicSpline:
            return "CUBICSPLINE";
        case v3d::animation::Channel::Interpolation::Linear:
            break;
    }
    return "LINEAR";
}

std::size_t valuesOf(const Track& track, Buffer* buffer) {
    if (!track.whole) {
        return buffer->addFloats(track.values, track.width, std::nullopt, false);
    }
    std::vector<std::uint16_t> wholes;
    wholes.reserve(track.values.size());
    for (const float value : track.values) {
        wholes.push_back(static_cast<std::uint16_t>(value));
    }
    return buffer->addWholes(wholes);
}

boost::json::object targetOf(const Track::Target& target) {
    if (target.node) {
        return { { "node", *target.node }, { "path", target.path } };
    }
    return { { "path", "pointer" }, { "extensions", { { "KHR_animation_pointer", { { "pointer", target.path } } } } } };
}

};  // namespace

std::size_t addAnimation(const std::string& name, const Played& played, std::size_t rig, Document* document) {
    boost::json::array samplers;
    boost::json::array channels;
    std::map<std::vector<float>, std::size_t> times;
    const auto timesOf = [&times, document](const std::vector<float>& keyed) {
        const auto [found, made] = times.try_emplace(keyed, 0);
        if (made) {
            found->second = document->buffer->addFloats(keyed, 1, std::nullopt, true);
        }
        return found->second;
    };
    for (const Track& track : played.tracks) {
        if (!track.target.node) {
            document->extensions.emplace("KHR_animation_pointer");
        }
        channels.push_back(boost::json::object{ { "sampler", samplers.size() }, { "target", targetOf(track.target) } });
        samplers.push_back(boost::json::object{ { "input", timesOf(track.times) }, { "output", valuesOf(track, document->buffer) },
            { "interpolation", nameOf(track.interpolation) } });
    }
    if (channels.empty()) {
        // an animation has at least one channel, and one that names no node keys nothing
        channels.push_back(boost::json::object{ { "sampler", 0 }, { "target", { { "path", "translation" } } } });
        samplers.push_back(boost::json::object{ { "input", timesOf({ 0.0F }) }, { "output", document->buffer->addFloats({ 0.0F, 0.0F, 0.0F }, 3, std::nullopt, false) } });
    }
    boost::json::object animation{ { "name", name }, { "channels", std::move(channels) }, { "samplers", std::move(samplers) } };
    if (!played.fields.empty()) {
        // each rig's keys are at its place in the list, and a rig before it has none
        boost::json::array rigs(rig, boost::json::object());
        rigs.push_back(played.fields);
        animation["extensions"] = boost::json::object{ { "V3D_rig", { { "rigs", std::move(rigs) } } } };
    }
    return document->add("animations", std::move(animation));
}

};  // namespace v3d::interchange::rig::write::internal
