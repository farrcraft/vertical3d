/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placed.h"

#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Space.h>

#include <cmath>
#include <cstddef>
#include <limits>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Local.h"

namespace v3d::animation::internal {

Placed::Placed(const Solved& pose, std::size_t joint, constraint::Space space) :
    joint_(joint),
    space_(space) {
    if (space == constraint::Space::Local) {
        place_ = pose.local(joint);
        matrix_ = matrixOf(place_);
    } else {
        matrix_ = pose.world(joint);
        // a joint with no width has no turn to read, so it takes the one its parent gives it
        const glm::quat above = nearest(pose.above(joint), {}).rotation;
        place_ = nearest(matrix_, { .rotation = above * pose.local(joint).rotation });
    }
}

const Pose::Joint& Placed::place() const noexcept {
    return place_;
}

const glm::mat4& Placed::matrix() const noexcept {
    return matrix_;
}

void Placed::put(const Pose::Joint& place, Solved* pose) const {
    if (space_ == constraint::Space::Local) {
        pose->place(joint_, place);
        return;
    }
    // the joint's axes seen from its own turn hold its scale and its shear
    glm::mat3 shape = glm::transpose(glm::mat3_cast(place_.rotation)) * glm::mat3(matrix_);
    for (glm::length_t axis = 0; axis < 3; axis++) {
        if (std::abs(place_.scale[axis]) > std::numeric_limits<float>::min()) {
            shape[axis] *= place.scale[axis] / place_.scale[axis];
        } else {
            shape[axis] = glm::vec3(0.0F);
            shape[axis][axis] = place.scale[axis];
        }
    }
    glm::mat4 world(glm::mat3_cast(place.rotation) * shape);
    world[3] = glm::vec4(place.translation, 1.0F);
    pose->place(joint_, world);
}

};  // namespace v3d::animation::internal
