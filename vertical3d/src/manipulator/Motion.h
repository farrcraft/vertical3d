/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <algorithm>
#include <cmath>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::manipulator {

/**
 * One motion event's worth of a manipulator's drag, about a pivot.
 *
 * A point moves by stretching along the frame's axes about the pivot, then turning about the
 * pivot, then moving by the offset. Each manipulator sets only its own part and leaves the
 * others at rest.
 **/
struct Motion {
    glm::vec3 offset{0.0F, 0.0F, 0.0F};
    glm::quat turn{1.0F, 0.0F, 0.0F, 0.0F};
    /**
     * How much to stretch along each axis of the frame. An object's own scale is
     * multiplied by it in the object's own axes.
     **/
    glm::vec3 stretch{1.0F, 1.0F, 1.0F};
};

/**
 * A move with the part that is only rounding dropped, so a drag along an axis changes one number.
 **/
inline glm::vec3 cleaned(glm::vec3 move) {
    // the share of a move below which its part along one axis is rounding
    constexpr float ROUNDING = 1e-5F;
    const float least = glm::length(move) * ROUNDING;
    for (int axis = 0; axis < 3; axis++) {
        if (std::abs(move[axis]) <= least) {
            move[axis] = 0.0F;
        }
    }
    return move;
}

/**
 * An object's own scale along one axis, stretched. It keeps its sign, so a mirrored object stays
 * mirrored. A stretch of 1 leaves it as it is, whatever it is.
 *
 * @param least the least the size of a stretched scale may be
 **/
inline float stretched(float scale, float stretch, float least) {
    return stretch == 1.0F ? scale : std::copysign(std::max(std::abs(scale) * stretch, least), scale);
}

};  // namespace v3d::editor::manipulator
