/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item::flat::outline {

/**
 * A polygon that shows the parts drawn after its slot only inside it, or only outside it.
 *
 * Its geometry is one face, whose loop is the polygon. Its points and its binds are as a mesh's.
 * The parts of the end slot are the last it clips. It clips to the front of the draw order when it
 * has no end slot, or when that slot is drawn before its own. While one clips, another does
 * nothing.
 **/
struct Clipping final {
    boost::shared_ptr<v3d::brep::BRep> geometry;
    std::vector<Mesh::Bind> binds{};
    std::int64_t end = 0;       /**< the id of the last slot it clips, or 0 for none **/
    bool outside = false;       /**< whether the parts show outside the polygon and not inside **/

    /**
     * Two are equal when they have one geometry between them, not copies of one.
     **/
    bool operator==(const Clipping& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat::outline
