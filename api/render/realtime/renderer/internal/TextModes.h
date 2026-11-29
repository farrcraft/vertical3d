/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/**
 * How a batch of quads is drawn, as the push constants of quad.frag and world.frag name it: a
 * picture multiplied into the colour, a distance field thresholded, or glyphs found from their
 * curves.
 *
 * C++ and GLSL both include this file, so each number is stated once for both. It holds only
 * what the two languages read alike.
 **/

#ifdef __cplusplus
#pragma once

#include <cstdint>

namespace v3d::render::realtime::renderer::internal {

using uint = std::uint32_t;
#endif

const uint PICTURE = 0U;
const uint DISTANCE = 1U;
const uint CURVES = 2U;

#ifdef __cplusplus
};  // namespace v3d::render::realtime::renderer::internal
#endif
