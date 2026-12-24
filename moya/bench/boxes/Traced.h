/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>

#include <cstdint>
#include <limits>
#include <vector>

namespace v3d::moya::bench::boxes {

/** What tracing a set of rays found, and the seconds the fastest round took. **/
struct Traced {
    std::vector<kernel::geometry::Hit> nearest;
    std::vector<std::uint32_t> any;
    double seconds { std::numeric_limits<double>::infinity() };
};

};  // namespace v3d::moya::bench::boxes
