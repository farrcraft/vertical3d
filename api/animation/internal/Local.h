/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>

#include <cstddef>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::animation::internal {

/**
 * A joint's local transform in a pose, or its rest one for a joint past the pose's end.
 **/
inline Pose::Joint localOf(const Skeleton& skeleton, const Pose& pose, std::size_t index) {
    if (index < pose.joints.size()) {
        return pose.joints[index];
    }
    const Skeleton::Joint& joint = skeleton.joints[index];
    return Pose::Joint{ joint.translation, joint.rotation, joint.scale };
}

inline glm::mat4 matrixOf(const Pose::Joint& local) {
    return glm::translate(glm::mat4(1.0F), local.translation) * glm::mat4_cast(local.rotation) * glm::scale(glm::mat4(1.0F), local.scale);
}

/**
 * The nearest translation, turn and scale to a transform. A mirroring is held as a negative scale
 * of x. A joint with no width keeps its turn.
 **/
Pose::Joint nearest(const glm::mat4& matrix, const Pose::Joint& was);

};  // namespace v3d::animation::internal
