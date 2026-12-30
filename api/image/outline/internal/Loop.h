/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include "Point.h"

namespace v3d::image::outline::internal {

/**
 * The outside of one island of pixels, anticlockwise as the picture is seen. Its lines run along
 * the sides of pixels, and it has a point at each turn.
 **/
struct Loop final {
    std::vector<Point> corners;     /**< the corner of a pixel at each turn **/
    /**
     * The same turns, with those where two pixels touch only at a corner moved apart. A loop passes
     * such a corner twice, and each pass is moved a quarter of a pixel into the empty pixel beside
     * it, so the loop does not touch itself.
     **/
    std::vector<Point> points;
};

};  // namespace v3d::image::outline::internal
