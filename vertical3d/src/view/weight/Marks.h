/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Scene.h>

#include "Shown.h"

#include <glm/vec4.hpp>

namespace v3d::editor::view::weight {

/**
 * The colour of the mark at a point in no weight group, and at one in too many. Neither is a colour
 * a weight is shown in.
 **/
inline constexpr glm::vec4 UNWEIGHTED{ 1.0F, 1.0F, 1.0F, 1.0F };
inline constexpr glm::vec4 CROWDED{ 1.0F, 0.20F, 0.90F, 1.0F };

/**
 * Append a small box at each point of the scene's meshes that is in no weight group, or in more
 * than the limit. A mesh with no weight group has none marked, and neither has one the views do not
 * show. The points are where the mesh's deformers leave them.
 * @param evaluation what the scene shows, or null for its own evaluation of the frame it is at
 **/
void mark(const scene::Scene& scene, const Shown& shown, v3d::render::realtime::canvas::Line* canvas,
    const scene::evaluation::Evaluation* evaluation = nullptr);

};  // namespace v3d::editor::view::weight
