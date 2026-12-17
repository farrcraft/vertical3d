/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The program the filter cases launch, compiled by nvcc to OptiX-IR and never by the host's
// compiler. Its module's any-hit and intersection programs ask the filter the cases trace with.

#include <moya/libmoya/device/cuda/Program.h>
#include <moya/libmoya/device/cuda/Tracing.h>
#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/cuda/support/programs/Filtered.h>

#include <cstdint>

MOYA_CUDA_TRACING(v3d::moya::tracing::cuda::RefusingTraversal)

/** Traces each ray, one to a pixel along x, through OptiX with a filter that refuses hits. **/
MOYA_CUDA_PROGRAM(moya_filtered) {
    const v3d::moya::tracing::cuda::Filtered & params = v3d::moya::device::cuda::launched<v3d::moya::tracing::cuda::Filtered>();
    v3d::moya::kernel::Item at;
    if (!v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at) || at.x >= params.rays.size) {
        return;
    }
    v3d::moya::tracing::cuda::Refusing nearest { .asked = &params.nearestAsked[at.x], .all = params.all };
    params.nearest[at.x] = params.traversal.nearest(params.rays[at.x], nearest);
    v3d::moya::tracing::cuda::Refusing any { .asked = &params.anyAsked[at.x], .all = params.all };
    params.any[at.x] = params.traversal.any(params.rays[at.x], any) ? 1U : 0U;
}
