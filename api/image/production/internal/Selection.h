/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

namespace v3d::image::production::internal {

/** The place in a file of a channel the file does not have, which is read as zero. **/
inline constexpr int MISSING = -1;

/**
 * Which of a file's channels make its image: how many there are, and the place among the file's of
 * each of the image's, in the image's order.
 **/
struct Selection {
    std::uint32_t channels { 0 };
    std::vector<int> places;
};

};  // namespace v3d::image::production::internal
