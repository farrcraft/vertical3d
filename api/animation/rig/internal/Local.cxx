/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Local.h"

#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>

namespace v3d::animation::rig::internal {

Pose::Joint localOf(const Rig& rig, const Pose& pose, std::size_t index) {
    if (index < pose.joints.size()) {
        return pose.joints[index];
    }
    const Joint& joint = rig.joints[index];
    return { .translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale, .shear = joint.shear, .inherit = joint.inherit };
}

};  // namespace v3d::animation::rig::internal
