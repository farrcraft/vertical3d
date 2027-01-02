/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

#include "Point.h"

namespace v3d::image::outline::internal {

/**
 * Three points in order.
 **/
struct Triangle final {
    Point a;
    Point b;
    Point c;

    /**
     * Twice the area, signed by which way the path from a through b to c turns as the picture is
     * seen. It is above 0 for a left turn, below 0 for a right one, and 0 for points in a line.
     **/
    std::int64_t turn() const {
        const Point along = b - a;
        const Point across = c - a;
        return (along.y * across.x) - (along.x * across.y);
    }

    /**
     * Whether a point is inside or on a side. A triangle with no area holds nothing.
     **/
    bool holds(const Point& point) const {
        const std::int64_t area = turn();
        if (area == 0) {
            return false;
        }
        const std::int64_t sign = area > 0 ? 1 : -1;
        return Triangle{a, b, point}.turn() * sign >= 0 &&
            Triangle{b, c, point}.turn() * sign >= 0 &&
            Triangle{c, a, point}.turn() * sign >= 0;
    }
};

};  // namespace v3d::image::outline::internal
