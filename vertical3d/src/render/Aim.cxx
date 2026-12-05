/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Aim.h"

#include <vertical3d/src/scene/Evaluation.h>
#include <vertical3d/src/scene/Placed.h>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::render {

Aim Aim::of(const scene::Placed& placed) {
    const glm::vec3 from(placed.world[3]);
    return Aim{ .from = from, .to = from + (scene::orientation(placed.world) * glm::vec3(0.0F, 0.0F, 1.0F)) };
}

};  // namespace v3d::editor::render
