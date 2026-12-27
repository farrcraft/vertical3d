/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>
#include <api/animation/rig/Clip.h>

#include <vector>

#include <glm/vec2.hpp>

namespace v3d::interchange::rig::write::internal {

/**
 * A joint's keyed angle as the keys of a quaternion about z.
 *
 * A quaternion turns the short way from one key to the next. Where the angle turns by half a circle
 * or more between two, keys are added between them, which leave the angle as it is at every time.
 **/
struct Turns final {
    std::vector<float> times{};
    std::vector<float> values{};  /**< four numbers a value, and three values a key for a cubic spline **/

    /**
     * @param keys the angle's keys, whose count of values is right for their interpolation
     **/
    static Turns of(const v3d::animation::rig::Clip::Keys<glm::vec2>& keys);
};

};  // namespace v3d::interchange::rig::write::internal
