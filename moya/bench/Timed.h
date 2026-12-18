/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/film/Snapshot.h>

#include <limits>

namespace v3d::moya::bench {

/** A picture, and the seconds the fastest of some renders of it took over their passes. **/
struct Timed {
    film::Snapshot picture;
    double seconds { std::numeric_limits<double>::infinity() };
};

};  // namespace v3d::moya::bench
