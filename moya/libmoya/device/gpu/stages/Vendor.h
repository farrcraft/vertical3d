/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// What the GPU layer's kernel code names of the compiler that builds it. HIP's and CUDA's
// compilers name the atomics atomicAdd, atomicOr and atomicExch and the qualifiers __device__ and
// __global__ alike. They differ in where a thread is in its launch, which launched() gives.
// Compiled by a GPU's compiler alone.
//
// Every entry on CUDA is an OptiX program, so a thread finds its place from OptiX's launch index
// there, and from its block and its place in the block on HIP.

#if defined(__HIP__)
#include <hip/hip_runtime.h>
#elif defined(__CUDACC__)
#include <optix.h>
#else
#error "the GPU layer's kernel code is compiled by HIP's or CUDA's compiler"
#endif

/** Marks a function a back end launches by its name, which is neither mangled nor overloaded. **/
#define MOYA_GPU_ENTRY extern "C" __global__

namespace v3d::moya::device::gpu::stages {

/** A thread's column and row in the grid of its launch, from the grid's upper left. **/
__device__ inline uint2 launched() {
#if defined(__HIP__)
    return make_uint2((blockIdx.x * blockDim.x) + threadIdx.x, (blockIdx.y * blockDim.y) + threadIdx.y);
#else
    const uint3 index = optixGetLaunchIndex();
    return make_uint2(index.x, index.y);
#endif
}

};  // namespace v3d::moya::device::gpu::stages
