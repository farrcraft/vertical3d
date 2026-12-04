/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// What an entry of a GPU back end reads to find its item. Compiled by a GPU's compiler alone.

#include <moya/libmoya/device/gpu/stages/Vendor.h>

#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/kernel/Launch.h>

namespace v3d::moya::device::gpu::stages {

/**
 * The item a thread runs: its place in the grid launched over a region, from the image's upper
 * left. A grid on HIP covers its region in whole blocks, so a thread past the region's right or
 * bottom edge has no item, and gives false. An OptiX launch is the region's own size.
 **/
__device__ inline bool item(const Region & region, kernel::Item & out) {
    const uint2 at = launched();
    if (at.x >= region.width || at.y >= region.height) {
        return false;
    }
    out = kernel::Item { .x = region.left + at.x, .y = region.top + at.y };
    return true;
}

};  // namespace v3d::moya::device::gpu::stages
