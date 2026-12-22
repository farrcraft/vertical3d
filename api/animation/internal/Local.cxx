/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Local.h"

#include <api/animation/Pose.h>

#include <limits>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

Pose::Joint nearest(const glm::mat4& matrix, const Pose::Joint& was) {
    const glm::mat3 axes(matrix);
    Pose::Joint joint;
    joint.translation = glm::vec3(matrix[3]);
    joint.scale = glm::vec3(glm::length(axes[0]), glm::length(axes[1]), glm::length(axes[2]));
    const glm::vec3 across = glm::cross(axes[0], axes[1]);
    if (glm::length(across) <= std::numeric_limits<float>::min()) {
        joint.rotation = was.rotation;
        return joint;
    }
    // the turn follows the x axis exactly and the y axis as nearly as a square corner allows
    glm::vec3 xAxis = axes[0] / joint.scale.x;
    const glm::vec3 zAxis = glm::normalize(across);
    const glm::vec3 yAxis = glm::cross(zAxis, xAxis);
    glm::vec3 facing = zAxis;
    if (glm::determinant(axes) < 0.0F) {
        // a mirroring is held as a negative scale of x
        joint.scale.x = -joint.scale.x;
        xAxis = -xAxis;
        facing = -zAxis;
    }
    joint.rotation = glm::normalize(glm::quat_cast(glm::mat3(xAxis, yAxis, facing)));
    return joint;
}

};  // namespace v3d::animation::internal
