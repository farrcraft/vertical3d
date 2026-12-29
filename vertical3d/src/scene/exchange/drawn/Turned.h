/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 * A turn, a scale and a move in a plane.
 **/
struct Turned final {
    glm::vec2 position{ 0.0F };
    float angle = 0.0F;         /**< in radians **/
    glm::vec2 scale{ 1.0F };

    /**
     * Those of a matrix, without its shear.
     *
     * Two angles half a turn apart, each with both scales reversed, give one matrix. An axis scaled
     * to nothing says nothing of the angle, and the other then does.
     *
     * @param before the frame before, whose angle this one is nearest to, or null for the first,
     *        which mirrors no x axis
     **/
    static Turned of(const glm::mat3& matrix, const Turned* before);

    glm::mat3 matrix() const;
};

};  // namespace v3d::editor::scene::exchange::drawn
