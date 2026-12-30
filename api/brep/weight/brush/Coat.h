/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

namespace v3d::brep::weight::brush {

/**
 * One group a stroke paints, and how much of the brush reaches each point.
 **/
struct Coat {
    Index group = 0;
    std::vector<float> shares;      /**< each vertex's share, 0 for one the brush does not reach **/
};

};  // namespace v3d::brep::weight::brush
