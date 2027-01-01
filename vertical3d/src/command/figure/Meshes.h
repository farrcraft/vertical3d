/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/store/Project.h>

#include <vector>

#include "Change.h"
#include "Linking.h"
#include "Named.h"
#include "Tracing.h"
#include "Weighing.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure {

/**
 * Make a region a mesh, which keeps its name, its colour, its images and its place in the skins.
 *
 * It is refused for a region that is a mesh already, for points and UVs that differ in number, and
 * for a triangle that names no point there is or one point twice. It is refused as well when a
 * point is in no triangle, or when more than two triangles share an edge.
 **/
[[nodiscard]] Change::Made makeMesh(const Change::Subject& subject, const Tracing& tracing);

/**
 * Add a mesh linked to the one the subject names, and put it in the skin the linking names. A slot
 * that shows nothing shows it. When the subject names a linked mesh, its source is the new one's as
 * well.
 **/
[[nodiscard]] Change::Made linkMesh(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Linking& linking);

/**
 * Give a linked mesh another source, as linkMesh() finds one.
 **/
[[nodiscard]] Change::Made changeSource(const Change::Subject& subject, const Named& source);

/**
 * Bind a mesh, a clip, a bounding box or a path to joints at the pose of the current frame, in
 * place of the joints it was bound to.
 *
 * Each joint gets a weight group, but for a path, which holds its weights by joint. It is the one
 * the joint has already, or one of the joint's name in the rig, which is added when the mesh does
 * not have it. A point with a weight on any of the joints keeps its weights. The others of a mesh
 * are weighed as mesh::weighLoose() weighs them, and the change says how many no joint reaches.
 * The others of the rest are each given wholly to the nearest joint, whose bone runs from its
 * origin along its x axis for its length. A path's point takes both its handles with it.
 *
 * The meshes that welds join to a mesh are bound at the same pose, as mesh::rebindWelded() binds
 * them, and the change names them.
 *
 * It is refused for a linked mesh, which is bound as its source is, for a region and a point, and
 * for a joint scaled to nothing. It is refused as well for a mesh with points to weigh that are all
 * in one place.
 *
 * @param joints joints of the figure, or none for those it is bound to. One that is not bound
 *        then takes every joint of the figure
 **/
[[nodiscard]] Change::Made bindRegion(const Change::Subject& subject, const std::vector<boost::shared_ptr<scene::item::flat::Joint>>& joints);

/**
 * Bind what bindRegion() binds to nothing, so that it moves with its slot's joint alone. It keeps
 * its weights.
 **/
[[nodiscard]] Change::Made unbindRegion(const Change::Subject& subject);

/**
 * Give points of what bindRegion() binds a weight on a joint it is bound to. With whole set, the
 * point's other joints take the difference where they can, and otherwise the joint named does. A
 * path's point is weighed with both its handles.
 *
 * The points a weld holds are left out, and the change names the mesh that weighs them. It is
 * refused when a weld holds every point.
 **/
[[nodiscard]] Change::Made weighRegion(const Change::Subject& subject, const Weighing& weighing);

};  // namespace v3d::editor::command::figure
