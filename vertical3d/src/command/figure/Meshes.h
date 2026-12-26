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
 * Add a mesh linked to the one the subject names, and put it in the default skin. A slot that shows
 * nothing shows it. When the subject names a linked mesh, its source is the new one's as well.
 **/
[[nodiscard]] Change::Made linkMesh(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Linking& linking);

/**
 * Give a linked mesh another source, as linkMesh() finds one.
 **/
[[nodiscard]] Change::Made changeSource(const Change::Subject& subject, const Named& source);

/**
 * Bind a mesh to joints at the pose of the current frame, in place of the joints it was bound to.
 *
 * Each joint gets a weight group. It is the one the joint has already, or one of the joint's name
 * in the rig, which is added when the mesh does not have it. A point that is in none of the joints'
 * groups is given wholly to the nearest joint, whose bone runs from its origin along its x axis for
 * its length. Any other point keeps its weights.
 *
 * It is refused for a linked mesh, which is bound as its source is, and for a joint scaled to
 * nothing.
 *
 * @param joints joints of the figure, or none for those the mesh is bound to. A mesh that is not
 *        bound then takes every joint of the figure
 **/
[[nodiscard]] Change::Made bindMesh(const Change::Subject& subject, const std::vector<boost::shared_ptr<scene::item::flat::Joint>>& joints);

/**
 * Bind a mesh to nothing, so that it moves with its slot's joint alone. It keeps its weights.
 **/
[[nodiscard]] Change::Made unbindMesh(const Change::Subject& subject);

/**
 * Give points of a bound mesh a weight in the group of a joint it is bound to. With whole set, the
 * point's other groups take the difference where they can, and otherwise the group changed does.
 **/
[[nodiscard]] Change::Made weighMesh(const Change::Subject& subject, const Weighing& weighing);

};  // namespace v3d::editor::command::figure
