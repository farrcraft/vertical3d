/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::interchange::mesh {

/**
 * A crease along the edge between two points, with a sharpness from 0 to 10, where 10 is
 * infinitely sharp.
 **/
struct Crease {
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    float sharpness = 0.0F;

    bool operator==(const Crease& other) const = default;
};

};  // namespace v3d::interchange::mesh
