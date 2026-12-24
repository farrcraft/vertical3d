/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>

#include "Channel.h"
#include "Event.h"

#include <string>
#include <vector>

/**
 * Skeletons, poses, animation clips, keyframe curves, and the tracks particle effects follow.
 **/
namespace v3d::animation {

struct Pose;

/**
 * A named set of channels and keys of constraints. Sampling it at a time gives a pose.
 **/
struct Clip final {
    std::string name;
    float duration{ 0.0F };  /**< the last key of any channel, constraint or event **/
    std::vector<Channel> channels;
    std::vector<Event::Key> events{};  /**< in the order of their times, for a Mixer to report **/
    constraint::Keys constraints{};      /**< the values of the skeleton's constraints, keyed **/
};

/**
 * Sample a clip, overwriting the joints and the constraints' values it animates and leaving every
 * other one as it is.
 *
 * A time before a channel's first key holds that key, and one after its last holds the last.
 *
 * @param clip the channels to sample. A channel that is malformed, or whose joint lies past the
 *        end of the pose, is skipped, as is a key of a constraint or a value the pose lacks.
 * @param time a time within the clip. Clock::sample() turns a playback's unwrapped time into
 *        one.
 * @param pose written to. It is sized by the caller, usually from rest().
 **/
void sample(const Clip& clip, float time, Pose* pose);

};  // namespace v3d::animation
