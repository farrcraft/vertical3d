/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Segment.h"

#include <algorithm>
#include <cstdint>

#include "Point.h"
#include "Triangle.h"

namespace v3d::image::outline::internal {

namespace {

/** Whether two lines with a common end run along each other from it. **/
bool overlap(const Triangle& ends) {
    const Point first = ends.b - ends.a;
    const Point second = ends.c - ends.a;
    return ends.turn() == 0 && (first.x * second.x) + (first.y * second.y) > 0;
}

/** Whether two numbers are on different sides of 0. **/
bool opposed(std::int64_t left, std::int64_t right) {
    return (left > 0 && right < 0) || (left < 0 && right > 0);
}

};  // namespace

/**
 **/
bool Segment::holds(const Point& point) const {
    return Triangle{from, to, point}.turn() == 0 &&
        point.x >= std::min(from.x, to.x) && point.x <= std::max(from.x, to.x) &&
        point.y >= std::min(from.y, to.y) && point.y <= std::max(from.y, to.y);
}

/**
 **/
bool Segment::meets(const Segment& other) const {
    if (from == other.from) {
        return overlap({from, to, other.to});
    }
    if (from == other.to) {
        return overlap({from, to, other.from});
    }
    if (to == other.from) {
        return overlap({to, from, other.to});
    }
    if (to == other.to) {
        return overlap({to, from, other.from});
    }
    if (holds(other.from) || holds(other.to) || other.holds(from) || other.holds(to)) {
        return true;
    }
    return opposed(Triangle{from, to, other.from}.turn(), Triangle{from, to, other.to}.turn()) &&
        opposed(Triangle{other.from, other.to, from}.turn(), Triangle{other.from, other.to, to}.turn());
}

};  // namespace v3d::image::outline::internal
