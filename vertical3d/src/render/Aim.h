/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Placed.h>

#include <glm/vec3.hpp>

namespace v3d::editor::render {

/** Where a light is, and the point one unit along its +z that it shines towards. **/
struct Aim {
    glm::vec3 from{ 0.0F };
    glm::vec3 to{ 0.0F, 0.0F, 1.0F };

    /** A light's aim from its placement. A light is not scaled, so it points as it is turned. **/
    static Aim of(const scene::evaluation::Placed& placed);
};

};  // namespace v3d::editor::render
