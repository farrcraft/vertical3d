/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/**
 * The tone table's size, and how its slices lie in the flat picture they are drawn into before
 * they are copied into the table.
 *
 * C++ and GLSL both include this file, so each number is stated once for both. It holds only
 * what the two languages read alike.
 **/

#ifdef __cplusplus
#pragma once

namespace v3d::render::realtime::renderer::internal {
#endif

// the entries along each of the table's sides
const int TONE_SIZE = 128;

// the slices side by side in one row of the flat picture
const int TONE_COLUMNS = 16;

#ifdef __cplusplus
};  // namespace v3d::render::realtime::renderer::internal
#endif
