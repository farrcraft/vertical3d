/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <vector>

#include "Shown.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::weight {

/**
 * The colour of the mark at a point no weight group moves, and at one in too many. Neither is a
 * colour a weight is shown in.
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

/**
 * Append a small box at each point of the figures' meshes that is in no group that follows a joint,
 * or in more groups than the limit. A mesh bound to no joint has none marked. The points are where
 * the joints bend them, and a linked mesh has those of its source where it is itself.
 * @param toward moves the marks toward the eye, so that the parts do not cover them
 **/
void mark(const std::vector<figure::Posed>& figures, const Shown& shown, const glm::mat4& toward, v3d::render::realtime::canvas::Line* canvas);

};  // namespace v3d::editor::view::weight
