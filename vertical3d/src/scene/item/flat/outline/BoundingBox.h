/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item::flat::outline {

/**
 * A polygon that a game tests hits against, of any number of points. Its geometry is one face,
 * whose loop is the polygon. Its points and its binds are as a mesh's.
 **/
struct BoundingBox final {
    boost::shared_ptr<v3d::brep::BRep> geometry;
    std::vector<Mesh::Bind> binds{};

    /**
     * Two are equal when they have one geometry between them, not copies of one.
     **/
    bool operator==(const BoundingBox& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat::outline
