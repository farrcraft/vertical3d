/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// What the GPU layer's kernel code names of the compiler that builds it: the atomics atomicAdd,
// atomicOr and atomicExch, the built-in indices of a thread and its block, and the qualifiers
// __device__ and __global__. HIP's and CUDA's compilers name each alike. Compiled by a GPU's
// compiler alone.

#if defined(__HIP__)
#include <hip/hip_runtime.h>
#elif !defined(__CUDACC__)
#error "the GPU layer's kernel code is compiled by HIP's or CUDA's compiler"
#endif

/** Marks a function a back end launches by its name, which is neither mangled nor overloaded. **/
#define MOYA_GPU_ENTRY extern "C" __global__
