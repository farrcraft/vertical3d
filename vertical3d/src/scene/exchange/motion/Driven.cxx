/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Driven.h"

#include <api/animation/Curve.h>
#include <api/interchange/Channel.h>
#include <vertical3d/src/scene/exchange/Keys.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Part.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::motion {

namespace {

/**
 * The value every curve of an item gives at a frame, by path.
 **/
std::map<std::string, float> sampleAll(const Curves& curves, float frame) {
    std::map<std::string, float> found;
    for (const auto& [path, curve] : curves) {
        if (!curve.empty()) {
            found[path] = curve.sample(frame);
        }
    }
    return found;
}

};  // namespace

/**
 **/
Driven::Driven(const item::Item& item, const Curves& curves, float rate) : item_(item), curves_(curves), rate_(rate) {
}

/**
 **/
std::optional<interchange::Channel> Driven::channel(const Part& part) const {
    Moving moving;
    float first = std::numeric_limits<float>::infinity();
    float last = -std::numeric_limits<float>::infinity();
    for (const std::string& path : part.paths) {
        const auto found = curves_.find(path);
        if (found == curves_.end() || found->second.empty()) {
            continue;
        }
        const std::vector<v3d::animation::Curve::Key>& keys = found->second.keys();
        first = std::min(first, keys.front().frame);
        last = std::max(last, keys.back().frame);
        if (keys.size() > 1) {
            moving.emplace_back(path, &found->second);
        }
    }
    if (!std::isfinite(first)) {
        return std::nullopt;
    }
    if (moving.empty()) {
        // every curve holds one value, which one key holds
        interchange::Channel made;
        made.times.push_back(first / rate_);
        made.values.push_back(part.of(at(first)));
        return made;
    }
    if (part.exact) {
        if (std::optional<interchange::Channel> made = keyed(part, moving)) {
            return made;
        }
    }
    return sampled(part, first, last);
}

/**
 **/
std::optional<interchange::Channel> Driven::keyed(const Part& part, const Moving& moving) const {
    const std::optional<interchange::Channel::Interpolation> interpolation = interpolationOf(moving);
    if (!interpolation) {
        return std::nullopt;
    }
    interchange::Channel made;
    made.interpolation = *interpolation;
    const std::vector<v3d::animation::Curve::Key>& reference = moving.front().second->keys();
    for (std::size_t key = 0; key < reference.size(); key++) {
        const float frame = reference[key].frame;
        made.times.push_back(frame / rate_);
        made.values.push_back(part.of(at(frame)));
        if (made.interpolation == interchange::Channel::Interpolation::CubicSpline) {
            made.inTangents.push_back(tangent(part, moving, key, true));
            made.outTangents.push_back(tangent(part, moving, key, false));
        }
    }
    return made;
}

/**
 **/
glm::vec4 Driven::tangent(const Part& part, const Moving& moving, std::size_t key, bool arriving) const {
    // a part is a sum of its properties, so its change for a change of theirs is the same at any
    // value. A tangent is in value per second, and a slope in value per frame
    const float frame = moving.front().second->keys()[key].frame;
    const std::map<std::string, float> at = sampleAll(curves_, frame);
    std::map<std::string, float> moved = at;
    for (const auto& [path, curve] : moving) {
        moved[path] += slopeOf(curve->keys(), key, arriving) * rate_;
    }
    return part.of(posed(item_.kind(), pose(item_), moved)) - part.of(posed(item_.kind(), pose(item_), at));
}

/**
 **/
interchange::Channel Driven::sampled(const Part& part, float first, float last) const {
    interchange::Channel made;
    for (const float frame : framesOver(first, last)) {
        glm::vec4 value = part.of(at(frame));
        // a quaternion and its negative are one rotation, and the one nearer the last turns the
        // short way to it
        if (part.turns && !made.values.empty() && glm::dot(made.values.back(), value) < 0.0F) {
            value = -value;
        }
        made.times.push_back(frame / rate_);
        made.values.push_back(value);
    }
    return made;
}

/**
 **/
Pose Driven::at(float frame) const {
    // as the scene evaluates a frame, whose curves keyed at different frames can cross between them
    Pose made = posed(item_.kind(), pose(item_), sampleAll(curves_, frame));
    made.lens = made.lens.clamped();
    made.emission = made.emission.clamped();
    return made;
}

};  // namespace v3d::editor::scene::exchange::motion
