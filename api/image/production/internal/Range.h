/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <limits>

namespace v3d::image::production::internal {

/** The first of a file's channels an image is read from, and the one past the last. **/
struct Range {
    int first { std::numeric_limits<int>::max() };
    int end { 0 };
};

};  // namespace v3d::image::production::internal
