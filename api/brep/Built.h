/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>

#include "BRep.h"

#include <boost/shared_ptr.hpp>

namespace v3d::brep {

/**
 * What build() made from input it accepted.
 *
 * mesh is never null. skipped counts the faces left out because they had fewer than three
 * distinct corners, which files hold where a triangle has collapsed to a line or a point.
 **/
struct Built {
    boost::shared_ptr<BRep> mesh;
    std::size_t skipped = 0;
};

};  // namespace v3d::brep
