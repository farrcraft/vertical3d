/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

#include <glm/gtc/type_precision.hpp>

namespace v3d::image::outline::internal {

/**
 * How many steps a pixel is cut into. Points lie on whole steps, so every test of which side of a
 * line a point is on is exact.
 **/
inline constexpr std::int64_t UNITS_PER_PIXEL = 32;

/** A place in the image in steps from its top left corner, with y down. **/
using Point = glm::i64vec2;

};  // namespace v3d::image::outline::internal
