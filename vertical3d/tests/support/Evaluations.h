/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <vector>

namespace v3d::editor::test {

/**
 * Tell an evaluator that holds nothing of every item of a scene.
 **/
void enter(const scene::Scene& scene, scene::evaluation::Evaluator* evaluator);

/**
 * What a scene shows at a frame without its pending edits, found on one thread by an evaluator that
 * has kept nothing.
 **/
scene::evaluation::Evaluation scratch(const scene::Scene& scene, float frame);

/**
 * Where an evaluation puts every item, the numbers of its lens and its emission, the offset of each
 * point of a lattice, and the points and normals of every mesh, as bits.
 **/
std::vector<std::uint32_t> bits(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation);

};  // namespace v3d::editor::test
