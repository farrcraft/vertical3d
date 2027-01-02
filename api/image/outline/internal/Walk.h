/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include "Loop.h"
#include "Mask.h"

namespace v3d::image::outline::internal {

/**
 * Walk around the outside of each island of a mask that has no holes. Pixels that touch at a side
 * or a corner are one island.
 *
 * @return a loop for each island, in the order their first pixels are met row by row
 **/
std::vector<Loop> walk(const Mask& mask);

};  // namespace v3d::image::outline::internal
