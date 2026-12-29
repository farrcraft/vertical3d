/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 * A mean of turns, and of the stretches before them, each by a weight.
 **/
class Turning final {
 public:
    void take(const glm::dquat& turn, const glm::dmat3& stretch, double weight);

    /**
     * @return the turn, or none when nothing was taken or the turns cancel out
     **/
    glm::dquat turn() const;

    glm::dmat3 stretch() const;

 private:
    glm::dquat turn_{ 0.0, 0.0, 0.0, 0.0 };
    glm::dmat3 stretch_{ 0.0 };
    double weight_ = 0.0;
};

};  // namespace v3d::editor::scene::deform::wrap
