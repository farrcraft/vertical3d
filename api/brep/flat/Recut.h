/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <cstddef>
#include <vector>

namespace v3d::brep::flat {

/**
 * What an edit of a flat mesh did to its parts.
 *
 * When the mesh was cut again, its faces, half edges and numbered edges are all new ones. An index
 * of one from before the edit names nothing in particular after it. When it was not, every part has
 * the index it had.
 **/
struct Recut final {
    bool cut = false;               /**< whether the mesh was cut into triangles again **/
    std::vector<Index> points;      /**< the vertex each vertex became, or INVALID_ID for one that went **/
    std::vector<Index> added;       /**< the new vertices, in the order they were given **/
    std::size_t released = 0;       /**< how many fixed edges went with a point that was removed **/
};

};  // namespace v3d::brep::flat
