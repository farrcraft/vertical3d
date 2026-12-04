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
 * The item a thread runs: its place in the grid of blocks launched over a region, from the image's
 * upper left. A grid covers its region in whole blocks, so a thread past the region's right or
 * bottom edge has no item, and gives false.
 **/
__device__ inline bool item(const Region & region, kernel::Item & out) {
    const unsigned int x = (blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned int y = (blockIdx.y * blockDim.y) + threadIdx.y;
    if (x >= region.width || y >= region.height) {
        return false;
    }
    out = kernel::Item { .x = region.left + x, .y = region.top + y };
    return true;
}

};  // namespace v3d::moya::device::gpu::stages
