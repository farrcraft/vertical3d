/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::image::production::layer::internal {

/** The density of a layer's painted mask and of its path, and whether either is feathered. **/
struct Softening {
    std::uint8_t painted { 255 };
    std::uint8_t path { 255 };
    bool feathered { false };
};

};  // namespace v3d::image::production::layer::internal
