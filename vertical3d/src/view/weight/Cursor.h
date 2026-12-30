/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::weight {

/**
 * The colour the brush is drawn in. No weight and no mark is shown in it.
 **/
inline constexpr glm::vec4 CURSOR{ 0.95F, 0.95F, 0.95F, 1.0F };

/**
 * How many sides each ring of the brush is drawn with.
 **/
inline constexpr unsigned int CURSOR_SIDES = 48;

/**
 * A brush lying on a surface, in the scene.
 **/
struct Cursor final {
    glm::vec3 middle{ 0.0F };
    glm::vec3 normal{ 0.0F, 0.0F, 1.0F };   /**< the way the surface faces there, as a unit vector **/
    float radius = 0.0F;
    float strength = 0.0F;                  /**< from 0 to 1 **/
};

/**
 * Append a brush as a ring as wide as it reaches and one inside it, whose radius is the brush's
 * strength of the first. A brush with no strength has the first alone.
 **/
void draw(const Cursor& cursor, v3d::render::realtime::canvas::Line* canvas);

};  // namespace v3d::editor::view::weight
