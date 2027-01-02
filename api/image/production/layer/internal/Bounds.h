/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <algorithm>
#include <cstdint>

namespace v3d::image::production::layer::internal {

/**
 * A rectangle of the canvas as a file gives it, the last row and column excluded. One whose edges
 * are the wrong way round is empty.
 **/
struct Bounds {
    std::int32_t top { 0 };
    std::int32_t left { 0 };
    std::int32_t bottom { 0 };
    std::int32_t right { 0 };

    std::uint64_t width() const {
        return static_cast<std::uint64_t>(std::max<std::int64_t>(std::int64_t { right } - left, 0));
    }
    std::uint64_t height() const {
        return static_cast<std::uint64_t>(std::max<std::int64_t>(std::int64_t { bottom } - top, 0));
    }
    bool empty() const {
        return width() == 0 || height() == 0;
    }
};

};  // namespace v3d::image::production::layer::internal
