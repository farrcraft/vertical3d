/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turning.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 **/
void Turning::take(const glm::dquat& turn, const glm::dmat3& stretch, double weight) {
    // a turn and its negative are one turn, and the nearer of the two is added
    turn_ += turn * (glm::dot(turn_, turn) < 0.0 ? -weight : weight);
    stretch_ += stretch * weight;
    weight_ += weight;
}

/**
 **/
glm::dquat Turning::turn() const {
    const double length = glm::length(turn_);
    return length > 0.0 ? turn_ / length : glm::dquat(1.0, 0.0, 0.0, 0.0);
}

/**
 **/
glm::dmat3 Turning::stretch() const {
    return weight_ > 0.0 ? stretch_ / weight_ : glm::dmat3(1.0);
}

};  // namespace v3d::editor::scene::deform::wrap
