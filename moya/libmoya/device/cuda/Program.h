/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// What a program of the CUDA device reads of its launch: the entry's parameters and the region it
// runs. A source of programs includes it once, since it defines the launch's variable, which every
// pipeline names moya_launch. Compiled by nvcc alone.

#include <moya/libmoya/device/cuda/Launch.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>

#if !defined(__CUDACC__)
#error "a program of the CUDA device is compiled by nvcc"
#endif

/**
 * Defines a ray generation program, which the CUDA device launches by its name. A program's kind
 * is given to OptiX by its name's prefix, so the function is named __raygen__ and then the entry's
 * name, such as __raygen__moya_resolve for moya_resolve.
 **/
#define MOYA_CUDA_PROGRAM(entry) MOYA_GPU_ENTRY void __raygen__##entry()

/** The launch a program runs in, which OptiX fills from the host's before the launch starts. **/
extern "C" {
__constant__ v3d::moya::device::cuda::Launch moya_launch;
}

namespace v3d::moya::device::cuda {

/** The entry's parameters, of the type the entry takes. **/
template <typename P>
__device__ inline const P & launched() {
    return *static_cast<const P *>(moya_launch.params);
}

/** The region the launch runs. **/
__device__ inline gpu::Region region() {
    return gpu::Region { .left = moya_launch.left, .top = moya_launch.top, .width = moya_launch.width, .height = moya_launch.height };
}

};  // namespace v3d::moya::device::cuda
