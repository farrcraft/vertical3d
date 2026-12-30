/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>

#include "Weighed.h"
#include "Weighing.h"

/*
 * Weights made from the joints a skin follows, by each joint's distance through the inside of the
 * mesh. The joints are where they were when the mesh was bound to them, whatever pose is shown.
 */
namespace v3d::editor::command::skin {

/**
 * Weigh points of a geometry by the joints of a skin.
 *
 * A point that is weighed leaves the skin's other groups, and its weights then sum to one with
 * those of the locked groups. The groups the skin does not bind keep their weights. Several groups
 * that follow one joint share its weight equally.
 *
 * With groups named, those take the weights they would have if every group were weighed. The skin's
 * other groups share the rest in the proportions they had. Where a point is in none of the others,
 * they are weighed too.
 *
 * @param geometry the geometry of the skin's mesh item, or a copy of it
 * @return what was done, or why nothing was. It refuses a named group that is locked or that the
 *         skin does not bind, a skin that follows no joint, and what brep::weight::automatic() does
 **/
[[nodiscard]] std::expected<Weighed, v3d::type::Failure> weighByJoints(v3d::brep::BRep* geometry, const scene::Scene& scene,
    const scene::deform::Skinning& skinning, const Weighing& weighing);

/**
 * Make the weights of a skinned mesh's points again, as weighByJoints() does. It is refused when no
 * joint reaches any of the points.
 *
 * @param subject the item, and its skin by name, or an empty name for its only one
 **/
[[nodiscard]] weight::Change::Made automatic(const Deform::Subject& subject, const Weighing& weighing);

};  // namespace v3d::editor::command::skin
