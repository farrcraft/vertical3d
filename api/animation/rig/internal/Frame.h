/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cstdint>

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
     * The pose below with the numbers the clip keys at the time. A slot whose deform the clip does
     * not key has none.
     **/
    Pose keyed(const Rig& rig, const Pose& below) const;

    /**
     * The pose below with the frame mixed over it or added to it, by the reach.
     *
     * @param over what keyed() gave, bent as below is
     **/
    Pose laid(const Rig& rig, const Pose& below, const Pose& over) const;
};

/**
 * Give a slot weights for a mesh, all 0 when it had none for it.
 *
 * @param mesh an index into the rig's attachments, or -1 for none
 **/
void bend(const Rig& rig, std::int32_t mesh, Pose::Slot* slot);

/**
 * Give each slot whose deform is not for the mesh the pose below bends that pose's weights.
 **/
void bendAs(const Pose& below, Pose* over);

};  // namespace v3d::animation::rig::internal
