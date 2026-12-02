/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/stages/Wave.h>
#include <moya/libmoya/device/hip/Textures.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>

#include <cstdint>

namespace v3d::moya::device::hip::stages {

/**
 * What each of the HIP device's stage kernels reads: the integrator's inputs, which read textures
 * through the device's pool of pages, the wave, and how many items the launch runs. A stage that
 * runs a list runs one item for each path in it. Generate runs one for each path of the wave, or of
 * the wave's list to generate again, and accumulate one for each pixel.
 **/
template <kernel::geometry::Traversal T>
struct Params {
    kernel::integrate::Paths<T, Textures> paths;
    Wave wave;
    std::uint32_t count { 0 };
};

};  // namespace v3d::moya::device::hip::stages
