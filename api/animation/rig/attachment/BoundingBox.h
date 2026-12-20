/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Vertices.h>

namespace v3d::animation::rig::attachment {

/**
 * A polygon a game tests hits against. It is not drawn.
 **/
struct BoundingBox final {
    Vertices vertices;
};

};  // namespace v3d::animation::rig::attachment
