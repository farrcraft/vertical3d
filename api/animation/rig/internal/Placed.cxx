/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placed.h"

#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Compose.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Solved.h>

#include <cstddef>

namespace v3d::animation::rig::internal {

Pose::Joint placeOf(const Solved& pose, std::size_t joint, animation::constraint::Space space) {
    if (space == animation::constraint::Space::Local) {
        return pose.local(joint);
    }
    Pose::Joint place;
    localise(pose.world(joint), nullptr, &place);
    return place;
}

void put(const Pose::Joint& place, std::size_t joint, animation::constraint::Space space, Solved* pose) {
    if (space == animation::constraint::Space::Local) {
        pose->place(joint, place);
    } else {
        pose->place(joint, compose(place, nullptr));
    }
}

};  // namespace v3d::animation::rig::internal
