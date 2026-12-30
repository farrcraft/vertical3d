/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <cstddef>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::brep::build {

/**
 * What mesh() made from input it accepted.
 *
 * mesh is never null. skipped counts the faces left out because they had fewer than three
 * distinct corners, which files hold where a triangle has collapsed to a line or a point.
 * vertices holds the vertex each of the input's points became, or INVALID_ID for a point that was
 * to be welded and that no face names.
 **/
struct Built {
    boost::shared_ptr<BRep> mesh;
    std::size_t skipped = 0;
    std::vector<Index> vertices;
};

};  // namespace v3d::brep::build
