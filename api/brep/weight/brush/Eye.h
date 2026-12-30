/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec3.hpp>

namespace v3d::brep::weight::brush {

/**
 * Where a stroke is seen from, in the space of the stroke.
 **/
struct Eye {
    glm::vec3 at{ 0.0F };       /**< the place of the eye, or with parallel the direction toward it **/
    bool parallel = false;      /**< whether the view is orthographic, so the eye is as far as can be **/
};

};  // namespace v3d::brep::weight::brush
