/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/mat3x3.hpp>

namespace v3d::editor::command::figure {

/**
 * Where a joint of a figure stands at the current frame.
 **/
struct Standing final {
    glm::mat3 bind{ 1.0F };     /**< from the space of the points bound to the joint's own **/
    glm::mat3 placed{ 1.0F };   /**< from the joint's space to the figure's plane **/
};

};  // namespace v3d::editor::command::figure
