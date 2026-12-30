/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <vertical3d/src/scene/exchange/Keys.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <optional>

#include "Part.h"

#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::motion {

/**
 * An item and the curves that drive it, which gives the keys of each part of the item. It refers to
 * both.
 *
 * The keys are an interchange channel's, whose node and path the caller sets.
 **/
class Driven final {
 public:
    /**
     * @param rate the frames a second of the curves
     **/
    Driven(const item::Item& item, const Curves& curves, float rate);

    /**
     * The keys of one part, or none when no curve drives it.
     *
     * They are the curves' own keys where a channel can hold them, as exportScene() describes, and
     * the part's value on every frame otherwise.
     **/
    std::optional<v3d::interchange::Channel> channel(const Part& part) const;

    /**
     * The part's value at every frame from one to another, as linear keys.
     **/
    v3d::interchange::Channel sampled(const Part& part, float first, float last) const;

    /**
     * The item's pose at a frame, from what it holds and the values its curves give it there.
     **/
    Pose at(float frame) const;

 private:
    /**
     * A channel holding the part's curves' keys, or none when it cannot hold them exactly.
     *
     * @param moving the part's curves of more than one key
     **/
    std::optional<v3d::interchange::Channel> keyed(const Part& part, const Moving& moving) const;

    /**
     * A key's tangent in a channel that holds the part's curves' keys, in value per second.
     *
     * @param arriving the tangent the channel arrives at the key with, or else the one it leaves
     *        with
     **/
    glm::vec4 tangent(const Part& part, const Moving& moving, std::size_t key, bool arriving) const;

    const item::Item& item_;
    const Curves& curves_;
    float rate_;
};

};  // namespace v3d::editor::scene::exchange::motion
