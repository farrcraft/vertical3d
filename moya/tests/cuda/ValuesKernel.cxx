/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The program the values case launches, compiled by nvcc to OptiX-IR and never by the host's
// compiler. Each item computes the values of the case its x names.

#include <moya/libmoya/device/cuda/Program.h>
#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/support/gpu/programs/Values.h>

/** The values of each case. **/
MOYA_CUDA_PROGRAM(moya_values) {
    const v3d::moya::tracing::values::ValuesParams & params = v3d::moya::device::cuda::launched<v3d::moya::tracing::values::ValuesParams>();
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        params.values[at.x] = v3d::moya::tracing::values::valuesOf(params.inputs[at.x]);
    }
}
