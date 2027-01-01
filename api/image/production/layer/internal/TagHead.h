/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string_view>

namespace v3d::image::production::layer::internal {

/** The start of a tagged block: its key, as a Tag has it, and how many bytes its data takes. **/
struct TagHead {
    std::string_view key;
    std::uint64_t length { 0 };
};

};  // namespace v3d::image::production::layer::internal
