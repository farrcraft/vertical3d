/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The kernel the values case launches, compiled by ROCm's clang as HIP and never by the host's
// compiler. Each item computes the values of the case its x names.

#include <hip/hip_runtime.h>

#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/support/gpu/programs/Values.h>

/** The values of each case. **/
extern "C" __global__ void moya_values(const v3d::moya::tracing::values::ValuesParams * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        params->values[at.x] = v3d::moya::tracing::values::valuesOf(params->inputs[at.x]);
    }
}
