/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turn.h"
#include "Turns.h"

#include <api/animation/Channel.h>
#include <api/animation/rig/Clip.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::interchange::rig::write::internal {

namespace {

using Interpolation = v3d::animation::Channel::Interpolation;

// the most an angle may turn between two keys, in radians. It is a little under half a circle
constexpr float MOST = 3.0F;

/**
 * A spline part of the way from one key to the next.
 **/
Turn between(const Turn& from, const Turn& to, float part) {
    const float length = to.time - from.time;
    const float leaving = from.out * length;
    const float arriving = to.in * length;
    const float turned = to.angle - from.angle;
    const float squared = part * part;
    // the Hermite curve measured from the first angle, and its slope
    const float angle = from.angle + (((squared * part) - (2.0F * squared) + part) * leaving) + (((3.0F * squared) - (2.0F * squared * part)) * turned) +
        (((squared * part) - squared) * arriving);
    const float slope = (((3.0F * squared) - (4.0F * part) + 1.0F) * leaving) + (6.0F * (part - squared) * turned) + (((3.0F * squared) - (2.0F * part)) * arriving);
    return { .time = from.time + (length * part), .in = slope / length, .angle = angle, .out = slope / length };
}

/**
 * The keys to add between two, none of them a turn of half a circle from the next.
 **/
std::vector<Turn> added(const Turn& from, const Turn& to, Interpolation interpolation) {
    // more than this many keys between two is a turn too fast to see
    constexpr std::size_t PARTS = 4096;
    for (std::size_t parts = 1; parts <= PARTS; parts++) {
        std::vector<Turn> keys;
        for (std::size_t part = 1; part < parts; part++) {
            const float along = static_cast<float>(part) / static_cast<float>(parts);
            Turn key = between(from, to, along);
            if (interpolation == Interpolation::Linear) {
                key.angle = std::lerp(from.angle, to.angle, along);
            }
            keys.push_back(key);
        }
        float before = from.angle;
        bool near = true;
        for (const Turn& key : keys) {
            near = near && std::abs(key.angle - before) <= MOST;
            before = key.angle;
        }
        if (near && std::abs(to.angle - before) <= MOST) {
            // times that a float cannot tell apart are one key
            std::erase_if(keys, [&from, &to](const Turn& key) { return key.time <= from.time || key.time >= to.time; });
            const auto [same, end] = std::ranges::unique(keys, {}, &Turn::time);
            keys.erase(same, end);
            return keys;
        }
    }
    return {};
}

};  // namespace

Turns Turns::of(const v3d::animation::rig::Clip::Keys<glm::vec2>& keys) {
    const bool cubic = keys.interpolation == Interpolation::CubicSpline;
    std::vector<Turn> turns;
    for (std::size_t key = 0; key < keys.times.size(); key++) {
        const Turn turn = cubic ? Turn{ .time = keys.times[key], .in = keys.values[key * 3].x, .angle = keys.values[(key * 3) + 1].x, .out = keys.values[(key * 3) + 2].x } :
            Turn{ .time = keys.times[key], .angle = keys.values[key].x };
        // a value that is held jumps, and shows the same whichever way it turns
        if (key > 0 && keys.interpolation != Interpolation::Step) {
            std::ranges::copy(added(turns.back(), turn, keys.interpolation), std::back_inserter(turns));
        }
        turns.push_back(turn);
    }
    Turns made;
    for (const Turn& turn : turns) {
        const float sine = std::sin(turn.angle * 0.5F);
        const float cosine = std::cos(turn.angle * 0.5F);
        made.times.push_back(turn.time);
        // the quaternion's own rate is the angle's, halved, along the circle
        if (cubic) {
            made.values.insert(made.values.end(), { 0.0F, 0.0F, cosine * 0.5F * turn.in, -sine * 0.5F * turn.in });
        }
        made.values.insert(made.values.end(), { 0.0F, 0.0F, sine, cosine });
        if (cubic) {
            made.values.insert(made.values.end(), { 0.0F, 0.0F, cosine * 0.5F * turn.out, -sine * 0.5F * turn.out });
        }
    }
    return made;
}

};  // namespace v3d::interchange::rig::write::internal
