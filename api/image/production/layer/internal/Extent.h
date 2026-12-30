/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace v3d::image::production::layer::internal {

/** What a channel's samples are: how many across and down, and how many bytes each takes. **/
struct Extent {
    std::uint64_t width { 0 };
    std::uint64_t height { 0 };
    std::size_t sampleBytes { 1 };
};

};  // namespace v3d::image::production::layer::internal
