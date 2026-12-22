/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/Springs.h>
#include <api/ecs/Forces.h>

#include <vector>

#include <boost/shared_ptr.hpp>

#include <entt/entt.hpp>

namespace v3d::ecs::component {

/**
 * The animation clips an entity is playing, on the layers of its mixer, and the springs of its
 * skeleton's constraints.
 *
 * advance() steps it once per simulation step. To draw between steps, a game keeps a
 * Previous<Mixer> next to its Previous<Transform>, and ecs::interpolated() blends the two values.
 * The component holds no pose. The pose is sampled from it and solved at draw time.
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

    /**
     * The skeleton whose constraints the springs are for, shared with every entity that uses the
     * same model. The springs stay at rest when this is null.
     **/
    boost::shared_ptr<const animation::Skeleton> skeleton{};

    /**
     * How the entity's physics constraints swing. A game that puts the entity somewhere else calls
     * reset() or carry() on it before the next step.
     **/
    animation::Springs springs{};
};

/**
 * Move one mixer on by a step, in seconds. Its springs move as if the entity stood still at the
 * origin.
 **/
void advance(Mixer* mixer, float step);

/**
 * Move one mixer on by a step, then its springs, with its constraints solved over the pose its
 * clips give.
 **/
void advance(Mixer* mixer, const animation::Springs::Motion& motion);

/**
 * Move every entity's mixer and springs on by a step, in seconds. Call it from simulate(), after
 * snapshot() and after the entities have moved, since the springs follow each entity's Transform.
 **/
void advance(entt::registry& registry, float step, const Forces& forces = {});

/**
 * Pose a mixer's skeleton by its clips and then its constraints, without stepping anything. Drawing
 * gives it a mixer from ecs::interpolated().
 *
 * @param mixer what plays. One with no skeleton gives a pose with no joints
 * @param out written to, so a caller can reuse one across frames
 **/
void solve(const Mixer& mixer, animation::Solved* out);

/**
 * The mixer alpha of the way from one step to the next, as animation::interpolate() draws it, with
 * its springs drawn the same way. ecs::interpolated() uses it to draw a mixer between steps.
 **/
Mixer interpolate(const Mixer& from, const Mixer& to, float alpha);

};  // namespace v3d::ecs::component
