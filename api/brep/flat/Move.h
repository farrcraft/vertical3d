/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <glm/vec2.hpp>

namespace v3d::brep::flat {

/**
 * Where a point of a flat mesh is to go.
 **/
struct Move final {
    Index point = 0;            /**< the vertex that moves **/
    glm::vec2 to{ 0.0F };       /**< its new place in the plane **/
};

};  // namespace v3d::brep::flat
