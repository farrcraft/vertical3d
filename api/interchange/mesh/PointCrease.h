/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::interchange::mesh {

/**
 * A crease at a point, with a sharpness from 0 to 10, where 10 is infinitely sharp.
 **/
struct PointCrease {
    std::uint32_t point = 0;
    float sharpness = 0.0F;

    bool operator==(const PointCrease& other) const = default;
};

};  // namespace v3d::interchange::mesh
