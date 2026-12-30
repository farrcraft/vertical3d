/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace v3d::image::production::layer::internal {

/** One block of a file's further information, and the four characters that say what it holds. **/
struct Tag {
    std::string_view key;
    std::span<const std::uint8_t> data;
};

};  // namespace v3d::image::production::layer::internal
