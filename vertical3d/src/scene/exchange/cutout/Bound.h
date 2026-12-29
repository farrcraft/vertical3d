/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 * Points with the triangles or the polygon through them, and what binds them.
 **/
struct Bound final {
    boost::shared_ptr<v3d::brep::BRep> geometry;
    std::vector<item::flat::Mesh::Bind> binds{};
};

};  // namespace v3d::editor::scene::exchange::cutout
