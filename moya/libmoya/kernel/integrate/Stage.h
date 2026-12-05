/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::kernel::integrate {

/**
 * The stage a path runs next. Each stage gives the next one: the CPU runs them back to back on
 * one thread, and a GPU appends the path to that stage's queue.
 *
 * - Intersect traces the path's ray to its nearest hit.
 * - Medium tracks the path through the medium it is in, up to that hit.
 * - Surface shades the hit: a light's shape, a surface the path passes by, or a shading point
 *   where it takes a light sample and scatters.
 * - Leave gathers the lights a ray that met nothing meets.
 * - Ended is a path with nothing left to run, whose light is ready to be added to its pixel.
 **/
enum class Stage : std::uint8_t {
    Intersect,
    Medium,
    Surface,
    Leave,
    Ended,
};

};  // namespace v3d::moya::kernel::integrate
