/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Vertices.h>

#include <vector>

namespace v3d::animation::rig::attachment {

/**
 * A Bezier path that constraints lay joints along. It is not drawn.
 **/
struct Path final {
    /**
     * The control points: the in handle, the point and the out handle of each point along the
     * path.
     **/
    Vertices vertices;
    std::vector<float> lengths;  /**< the length of each curve **/
    bool closed{ false };
    bool constantSpeed{ true };
};

};  // namespace v3d::animation::rig::attachment
