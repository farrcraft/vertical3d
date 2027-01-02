/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::image::production::layer {

/**
 * Where a PSD or a PSB holds its layers, and what the rest of the file needs said of them.
 *
 * - begin and end are the first byte of the section that holds the layers, which is the section's
 *   own length, and the one past its last. The merged picture starts at end.
 * - alpha is whether the merged picture has one. Nothing outside the section says so.
 * - bits is how many a sample takes.
 * - wide is whether the file is a PSB, whose lengths take more bytes.
 **/
struct Section {
    std::uint64_t begin { 0 };
    std::uint64_t end { 0 };
    bool alpha { false };
    std::uint16_t bits { 0 };
    bool wide { false };
};

};  // namespace v3d::image::production::layer
