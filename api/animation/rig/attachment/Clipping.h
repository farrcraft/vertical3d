/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Vertices.h>

#include <cstdint>

namespace v3d::animation::rig::attachment {

/**
 * A polygon that clips the parts drawn after it, from its own slot to its end slot.
 **/
struct Clipping final {
    Vertices vertices;

    /**
     * The last slot clipped, an index into the rig's slots, or -1 to clip to the end of the
     * draw order.
     **/
    std::int32_t end{ -1 };

    /**
     * Whether the parts are kept outside the polygon, rather than inside it.
     **/
    bool outside{ false };
};

};  // namespace v3d::animation::rig::attachment
