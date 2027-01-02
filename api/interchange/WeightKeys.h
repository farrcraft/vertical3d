/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>

#include <cstddef>
#include <vector>

namespace v3d::interchange {

/**
 * The keyed weights of a node, one for each target of its mesh. A node has one of these at most
 * on the timeline, and one in each clip.
 *
 * Every weight is keyed at the same times. values holds each key's weights in the order of the
 * mesh's targets, one key after another. The tangents of a cubic spline are laid out as the values
 * are, in weight per second. The keys play as a Channel's do.
 **/
struct WeightKeys {
    std::size_t node = 0;
    Channel::Interpolation interpolation = Channel::Interpolation::Linear;
    /**
     * The key times in seconds, rising.
     **/
    std::vector<float> times {};
    std::vector<float> values {};
    std::vector<float> inTangents {};
    std::vector<float> outTangents {};

    bool operator==(const WeightKeys&) const = default;
};

/**
 * @param keys the keys to check
 * @param targets how many targets the node's mesh has
 * @return whether some keys hold a weight for each target at each time, and tangents too when they
 *         are a spline
 **/
bool fits(const WeightKeys& keys, std::size_t targets);

/**
 * The weights at a time in seconds, one for each target. Before the first key they are the first
 * key's, and after the last key the last key's.
 *
 * @return nothing when the keys do not hold as many weights at each time
 **/
std::vector<float> sample(const WeightKeys& keys, float time);

};  // namespace v3d::interchange
