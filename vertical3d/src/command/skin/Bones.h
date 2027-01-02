/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/Bones.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Scene.h>

#include <vector>

namespace v3d::editor::command::skin {

/**
 * The bones of a joint a skin follows, as a view draws them, in the space of the skin's points. The
 * joint is one of a skeleton, or a 2D joint of a figure.
 *
 * There is one to each joint beneath it, past an item of another kind that stands between the two.
 * A joint with none beneath it has one to its own tip. Each joint the skin follows is where it was
 * when the mesh was bound to it, so the bones fit the mesh as it was modelled in any pose. A joint
 * beneath it that the skin does not follow is where it now stands from the joint.
 *
 * @param evaluation where the scene's items are
 * @param bind the joint's, which is one of the skinning's
 * @return the bones, or none when the scene does not have the joint
 **/
std::vector<v3d::brep::weight::Bones::Segment> bones(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation,
    const scene::deform::Skinning& skinning, const scene::deform::Skinning::Bind& bind);

};  // namespace v3d::editor::command::skin
