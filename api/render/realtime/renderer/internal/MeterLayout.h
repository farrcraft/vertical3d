/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/**
 * How far each pass of the exposure meter reduces what it reads. C++ sizes the meter's targets by
 * it and GLSL reads by it.
 *
 * C++ and GLSL both include this file, so the number is stated once for both. It holds only what
 * the two languages read alike.
 **/

#ifdef __cplusplus
#pragma once

namespace v3d::render::realtime::renderer::internal {
#endif

// the texels each pass averages into one, along each side
const int METER_SIDE = 4;

#ifdef __cplusplus
};  // namespace v3d::render::realtime::renderer::internal
#endif
