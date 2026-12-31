/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/item/flat/Region.h>

#include <expected>

#include <boost/shared_ptr.hpp>

/**
 * The geometry of a figure's meshes, made and edited.
 **/
namespace v3d::editor::command::figure::mesh {

/**
 * The geometry a tracing makes of a region. Each point is the vertex of the same number.
 *
 * @return the geometry, or why there is none, as makeMesh() refuses it
 **/
[[nodiscard]] std::expected<boost::shared_ptr<v3d::brep::BRep>, v3d::type::Failure> built(const scene::item::flat::Region& region, const Tracing& tracing);

};  // namespace v3d::editor::command::figure::mesh
