/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/skin/Weighed.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>
#include <vector>

/*
 * Weights of a figure's mesh made from the joints it is bound to, by each joint's distance through
 * the inside of the mesh. The joints are where they were when the mesh was bound to them, whatever
 * pose is shown.
 */
namespace v3d::editor::command::figure::mesh {

/**
 * Weigh points of a mesh by the joints it is bound to, as skin::weighByJoints() weighs a mesh item's.
 *
 * A point that no joint reaches through the mesh goes to the joint whose own bone is nearest in a
 * straight line, of those whose group is not locked. That is measured in the space of the points.
 *
 * @param geometry the mesh's geometry, or a copy of it, which has the group of each bind
 * @return what was done, or why nothing was. Its unreached points are those given to the nearest
 **/
[[nodiscard]] std::expected<skin::Weighed, v3d::type::Failure> weighByJoints(v3d::brep::BRep* geometry, const scene::Scene& scene,
    const std::vector<scene::item::flat::Mesh::Bind>& binds, const skin::Weighing& weighing);

/**
 * @return a sentence that counts the points given to the nearest joint, to put after what was done,
 *         or nothing when there are none
 **/
std::string strayed(const skin::Weighed& weighed);

/**
 * Make the weights of a mesh's points again, as weighByJoints() does.
 *
 * It is refused for anything but a mesh with geometry of its own, for a mesh that is bound to no
 * joint, and for no points.
 **/
[[nodiscard]] Change::Made automatic(const Change::Subject& subject, const skin::Weighing& weighing);

};  // namespace v3d::editor::command::figure::mesh
