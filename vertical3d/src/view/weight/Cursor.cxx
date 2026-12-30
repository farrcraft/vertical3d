/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cursor.h"

#include <api/render/realtime/canvas/Line.h>

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::weight {

/**
 **/
void draw(const Cursor& cursor, v3d::render::realtime::canvas::Line* canvas) {
    // any axis but one along the normal gives a direction in the plane of the surface
    const glm::vec3 beside = std::abs(cursor.normal.x) < 0.5F ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
    const glm::vec3 along = glm::normalize(glm::cross(cursor.normal, beside));
    const glm::vec3 across = glm::cross(cursor.normal, along);
    for (const float radius : { cursor.radius, cursor.radius * cursor.strength }) {
        if (radius > 0.0F) {
            canvas->circle({ .centre = cursor.middle, .axisU = along, .axisV = across, .radius = radius, .sides = CURSOR_SIDES }, CURSOR);
        }
    }
}

};  // namespace v3d::editor::view::weight
