/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <set>
#include <string>
#include <vector>

namespace v3d::editor::scene::deform::wrap {

/**
 * Whether a deformer of a mesh item is bound to a surface it does not fit, which leaves the mesh as
 * the deformers before it do. Binding it again makes it fit.
 *
 * @return nothing, or a failure that says which mesh changed. A deformer that is not a wrap, is not
 *         bound, or names a mesh the scene does not have gives nothing
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> fitting(const Scene& scene, const item::Mesh& mesh, const Deformer& deformer);

/**
 * The wraps of a scene that do not fit and have one of some geometries, as their own mesh's or as
 * that of the mesh they follow.
 *
 * @return each one's name and its mesh's, such as "Wrap of Shirt"
 **/
std::vector<std::string> unfitted(const Scene& scene, const std::set<const v3d::brep::BRep*>& geometries);

};  // namespace v3d::editor::scene::deform::wrap
