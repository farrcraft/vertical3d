/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <vector>

#include "Evaluation.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::evaluation {

/**
 * The points of a mesh item as the deformers before a place in its stack leave them. The deformer
 * at that place is given these.
 *
 * @param shown an evaluation of the scene, which gives the deformers' numbers and what they read
 * @param stack the item's deformers, some of which may be switched off
 * @param place from 0 for the first to run, to their count for the points after them all
 **/
std::vector<glm::vec3> beneath(const Scene& scene, const Evaluation& shown, const item::Mesh& mesh, const deform::Stack& stack, std::size_t place);

};  // namespace v3d::editor::scene::evaluation
