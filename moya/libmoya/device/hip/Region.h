/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::hip {

/**
 * The part of an image one launch of a HIP kernel runs: its upper left pixel and its size. Every
 * entry of the HIP device takes its parameters and a region, and runs one item for each pixel in
 * the region.
 **/
struct Region {
    std::uint32_t left { 0 };
    std::uint32_t top { 0 };
    std::uint32_t width { 0 };
    std::uint32_t height { 0 };
};

};  // namespace v3d::moya::device::hip
