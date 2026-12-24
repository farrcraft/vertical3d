/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Mixer.h>
#include <api/animation/Springs.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/ecs/Forces.h>

#include <cstddef>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <entt/entt.hpp>

namespace v3d::ecs::component {

/**
 * A cut-out figure on an entity: its rig, the skin it shows, the clips it is playing and the
 * springs of its rig's constraints.
 *
 * animate() steps it once per simulation step. To draw between steps, a game keeps a
 * Previous<Figure> next to its Previous<Transform>, and gives solve() what ecs::interpolated()
 * blends. The component holds no pose.
 *
 * The game chooses which clips play, and when, by calling the mixer's play() and queue(). It reads
 * what happened in a step from the mixer's notices().
 **/
struct Figure final {
    animation::Mixer mixer{};

    /**
     * The rig and the clips the mixer's entries index, shared with every entity on the same rig. A
     * figure with no rig has nothing to draw, and one with no clips stands in its setup pose.
     **/
    boost::shared_ptr<const animation::rig::Rig> rig{};
    boost::shared_ptr<const std::vector<animation::rig::Clip>> clips{};

    std::size_t skin{ 0 };  /**< the skin shown, an index into the rig's **/

    /**
     * How the figure's physics constraints swing. A game that puts the entity somewhere else calls
     * reset() or carry() on it before the next step.
     **/
    animation::Springs springs{};
};

/**
 * Move one figure's mixer on by a step, then its springs, with its constraints solved over the pose
 * its clips give.
 **/
void animate(Figure* figure, const animation::Springs::Motion& motion);

/**
 * Move every entity's figure on by a step, in seconds. Call it from simulate(), after snapshot()
 * and after the entities have moved, since the springs follow each entity's Transform.
 **/
void animate(entt::registry& registry, float step, const Forces& forces = {});

/**
 * Pose a figure by its clips and then its constraints, without stepping anything. Drawing gives it
 * a figure from ecs::interpolated(), and the result to animation::rig::parts().
 *
 * @param figure what plays. One with no rig gives a pose with no joints
 * @param out written to, so a caller can reuse one across frames
 **/
void solve(const Figure& figure, animation::rig::Solved* out);

/**
 * The figure alpha of the way from one step to the next, with its mixer and its springs drawn as
 * animation::interpolate() draws each. The skin is the later step's.
 **/
Figure interpolate(const Figure& from, const Figure& to, float alpha);

};  // namespace v3d::ecs::component
