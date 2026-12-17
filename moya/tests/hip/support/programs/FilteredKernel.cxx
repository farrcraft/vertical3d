/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The kernel the filter cases run, compiled by ROCm's clang as HIP and linked with HIP RT's device
// code, as the HIP device's own kernels are.

#include <hip/hip_runtime.h>

#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/hip/Tracing.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/hip/support/programs/Filtered.h>

#include <cstdint>

/** Traces each ray, one to a pixel along x, through HIP RT with a filter that refuses hits. **/
extern "C" __global__ void moya_filtered(const v3d::moya::tracing::hip::Filtered * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (!v3d::moya::device::gpu::stages::item(region, at) || at.x >= params->rays.size) {
        return;
    }
    const v3d::moya::tracing::hip::Refusing nearest { .asked = &params->nearestAsked[at.x], .all = params->all };
    params->nearest[at.x] = params->traversal.nearest(params->rays[at.x], nearest);
    const v3d::moya::tracing::hip::Refusing any { .asked = &params->anyAsked[at.x], .all = params->all };
    params->any[at.x] = params->traversal.any(params->rays[at.x], any) ? 1U : 0U;
}
