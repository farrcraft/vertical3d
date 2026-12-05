/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::gpu {

/**
 * The part of an image one launch on a GPU runs: its upper left pixel and its size. Every entry of
 * a GPU back end takes its parameters and a region, and runs one item for each pixel in the region.
 **/
struct Region {
    std::uint32_t left { 0 };
    std::uint32_t top { 0 };
    std::uint32_t width { 0 };
    std::uint32_t height { 0 };
};

};  // namespace v3d::moya::device::gpu
