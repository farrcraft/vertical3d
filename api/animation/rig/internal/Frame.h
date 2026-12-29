/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include "Reach.h"

namespace v3d::animation::rig::internal {

/**
 * One time of a clip, laid over a pose. It gives what can be mixed: joints, colours, deform weights
 * and constraints' numbers.
 **/
struct Frame final {
    const Clip* clip{ nullptr };  /**< a frame with none changes nothing **/
    float time{ 0.0F };
    float reference{ 0.0F };      /**< the time a change is measured from, for a frame that adds **/
    bool adds{ false };
    Reach reach{};

    /**
     * The pose below with the frame mixed over it or added to it, by the reach.
     **/
    Pose laid(const Rig& rig, const Pose& below) const;
};

};  // namespace v3d::animation::rig::internal
