/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>

#include <vector>

#include <boost/shared_ptr.hpp>

#include <entt/entt.hpp>

namespace v3d::ecs::component {

/**
 * The animation clips an entity is playing, on the layers of its mixer.
 *
 * advance() steps it once per simulation step. To draw between steps, a game keeps a
 * Previous<Mixer> next to its Previous<Transform>, and ecs::interpolated() blends the two values.
 * The component holds no pose. The pose is sampled from it at draw time.
 *
 * The game chooses which clips play, and when, by calling the mixer's play() and queue(). It reads
 * what happened in a step from the mixer's notices().
 **/
struct Mixer final {
    animation::Mixer mixer{};

    /**
     * The clips the mixer's entries index, shared with every entity playing the same model. The
     * step reads their event keys, and reports no events when this is null. An entity is drawn from
     * its mesh's own clips.
     **/
    boost::shared_ptr<const std::vector<animation::Clip>> clips{};
};

/**
 * Move one mixer on by a step, in seconds.
 **/
void advance(Mixer* mixer, float step);

/**
 * Move every entity's mixer on by a step, in seconds. Call it from simulate(), after snapshot().
 **/
void advance(entt::registry& registry, float step);

/**
 * The mixer alpha of the way from one step to the next, as animation::interpolate() draws it.
 * ecs::interpolated() uses it to draw a mixer between steps.
 **/
Mixer interpolate(const Mixer& from, const Mixer& to, float alpha);

};  // namespace v3d::ecs::component
