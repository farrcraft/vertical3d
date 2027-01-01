/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/weight/Spread.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/skin/Weighed.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <glm/mat3x3.hpp>

/*
 * Weights of a figure's mesh made from the joints it is bound to, by each joint's distance through
 * the inside of the mesh. The joints are where they were when the mesh was bound to them, whatever
 * pose is shown.
 */
namespace v3d::editor::command::figure::mesh {

/**
 * One of several meshes of a figure that are weighed as one.
 **/
struct Part final {
    v3d::brep::BRep* geometry = nullptr;    /**< the mesh's geometry, or a copy of it, which has the group of each bind **/
    std::vector<scene::item::flat::Mesh::Bind> binds{};
    skin::Weighing weighing{};              /**< with no points, the mesh only joins the others. Its spread is not read **/
    glm::mat3 placed{ 1.0F };               /**< from the space of its points to one that the parts share **/
};

/**
 * Weigh points of meshes by the joints they are bound to, as skin::weighByJoints() weighs several
 * geometries.
 *
 * A point that no joint reaches through the meshes goes to the joint of its own mesh whose own bone
 * is nearest in a straight line, of those whose group is not locked. That is measured in the space
 * of the points.
 *
 * @param parts at least one
 * @return what was done in each, or why nothing was. Its unreached points are those given to the
 *         nearest
 **/
[[nodiscard]] std::expected<std::vector<skin::Weighed>, v3d::type::Failure> weighByJoints(const std::vector<Part>& parts, const scene::Scene& scene,
    const v3d::brep::weight::Spread& spread);

/**
 * Weigh the points that no joint weighs, of a mesh and of those that welds hold to it, all as one.
 *
 * @param mesh the mesh's id, which is bound and has the group of each bind
 * @param setup what the figure holds, whose meshes receive copies of their geometry
 * @return what strayed() says of them all, or why none was weighed
 **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> weighLoose(const scene::Scene& scene, std::int64_t mesh, scene::item::flat::Setup* setup);

/**
 * @return a sentence that counts the points given to the nearest joint, to put after what was done,
 *         or nothing when there are none
 **/
std::string strayed(const skin::Weighed& weighed);

/**
 * Make the weights of a mesh's points again, as weighByJoints() does. The meshes that welds hold to
 * it are weighed as one with it and keep their own weights, so a joint reaches it through them.
 *
 * The points a weld holds are left out, and the change names the mesh that weighs them. It is
 * refused when a weld holds every point. It is refused as well for anything but a mesh with
 * geometry of its own, for a mesh that is bound to no joint, and for no points.
 **/
[[nodiscard]] Change::Made automatic(const Change::Subject& subject, const skin::Weighing& weighing);

};  // namespace v3d::editor::command::figure::mesh
