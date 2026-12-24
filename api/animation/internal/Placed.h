/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Space.h>

#include <cstddef>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

/**
 * A skeleton's joint in one space, taken apart so that a constraint can change its translation, its
 * turn or its scale and leave the others and any shear as they were.
 **/
class Placed final {
 public:
    /**
     * Take a joint apart. A mirroring is held as a negative scale of x in the skeleton's space, and
     * as the joint holds it relative to its parent.
     **/
    Placed(const Solved& pose, std::size_t joint, constraint::Space space);

    /**
     * @return the joint's place, with no shear
     **/
    const Pose::Joint& place() const noexcept;

    /**
     * @return the transform the joint was taken from
     **/
    const glm::mat4& matrix() const noexcept;

    /**
     * Pose the joint this was taken from with another place in the same space.
     **/
    void put(const Pose::Joint& place, Solved* pose) const;

 private:
    std::size_t joint_;
    constraint::Space space_;
    Pose::Joint place_;
    glm::mat4 matrix_;
};

};  // namespace v3d::animation::internal
