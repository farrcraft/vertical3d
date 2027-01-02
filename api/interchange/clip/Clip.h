/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>
#include <api/interchange/Channel.h>
#include <api/interchange/WeightKeys.h>

#include <cstddef>
#include <string>
#include <vector>

/**
 * The clips of a scene.
 **/
namespace v3d::interchange::clip {

/**
 * The name a clip is given when it has none.
 **/
inline constexpr const char* UNNAMED = "clip";

/**
 * A named set of keys, such as a walk, that plays apart from the scene's own timeline.
 *
 * Its times are its own. channels holds at most one channel for each part of a node, and
 * weightKeys one set at most for each node, as the scene's own lists do. A part of a node that no
 * channel keys is left as it is. constraintKeys keys the numbers and the switches of the scene's
 * constraints.
 **/
struct Clip {
    std::string name {};   /**< unique among the scene's clips **/
    std::vector<Channel> channels {};
    std::vector<WeightKeys> weightKeys {};
    v3d::animation::constraint::Keys constraintKeys {};

    bool operator==(const Clip& other) const;
};

/**
 * Add a clip to a scene's. A name that is taken gains _1, _2 and so on, and an empty one is
 * UNNAMED.
 *
 * @param clips the scene's clips, which gain the clip
 * @param clip the clip to add
 * @return the clip's index
 **/
std::size_t addClip(std::vector<Clip>* clips, Clip clip);

};  // namespace v3d::interchange::clip
