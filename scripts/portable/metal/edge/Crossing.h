/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::trial {

/**
 * An edge from a to b that a ray crosses at or near, and a point to either side of it. Each is in
 * the plane that the watertight triangle test shears a ray into, with the ray at the origin. The
 * edge is shared by the triangles a, b, left and b, a, right.
 **/
struct Crossing {
    float a[2];
    float b[2];
    float left[2];
    float right[2];
};

};  // namespace v3d::trial
