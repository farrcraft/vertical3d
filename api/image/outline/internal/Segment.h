/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Point.h"

namespace v3d::image::outline::internal {

/**
 * A straight line between two different points.
 **/
struct Segment final {
    Point from;
    Point to;

    /**
     * Whether a point is on the line, its ends included.
     **/
    bool holds(const Point& point) const;

    /**
     * Whether two lines share any point but one end that both have.
     **/
    bool meets(const Segment& other) const;
};

};  // namespace v3d::image::outline::internal
