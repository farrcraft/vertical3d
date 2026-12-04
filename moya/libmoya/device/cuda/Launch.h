/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * What every OptiX launch of the CUDA device gives its program: the address of the entry's
 * parameters in the GPU's memory, and the region it runs, as a HIP entry takes them. Its layout is
 * the same on the host and the device.
 *
 * A program reads it from a constant variable, which CUDA allows no constructor, so its members
 * have no initializers, and the region is held as its four parts.
 **/
struct Launch {
    const void * params;
    std::uint32_t left;
    std::uint32_t top;
    std::uint32_t width;
    std::uint32_t height;
};

};  // namespace v3d::moya::device::cuda
