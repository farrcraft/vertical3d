/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Scene.h>

#include "Evaluation.h"

namespace v3d::editor::scene::evaluation {

/**
 * Where the items of a scene would be with no constraints. A change to a rig is worked out from
 * this, since it changes items' own values, and the constraints are solved again after it.
 *
 * @param shown an evaluation of the scene
 * @return the evaluation with the places alone changed. The shapes are still those shown
 **/
Evaluation unsolved(const Scene& scene, const Evaluation& shown);

};  // namespace v3d::editor::scene::evaluation
