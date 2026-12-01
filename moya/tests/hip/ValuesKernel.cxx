/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The kernel the values case launches, compiled by ROCm's clang as HIP and never by the host's
// compiler. Each thread computes the values of one case.

#include <hip/hip_runtime.h>

#include <cstdint>

#include "Values.h"

/** The values of each of count cases. **/
extern "C" __global__ void moya_values(const v3d::moya::tracing::hip::Inputs * inputs, v3d::moya::tracing::hip::Values * values, std::uint32_t count) {
    const std::uint32_t at = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (at < count) {
        values[at] = v3d::moya::tracing::hip::valuesOf(inputs[at]);
    }
}
