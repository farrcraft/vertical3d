/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The kernels the launch cases run, compiled by ROCm's clang as HIP and never by the host's
// compiler.

#include <hip/hip_runtime.h>

#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/support/gpu/programs/Launches.h>

/** Counts each pixel once each time it runs. **/
extern "C" __global__ void moya_count(const v3d::moya::tracing::launches::Counts * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        params->counts[(at.y * params->width) + at.x] += 1;
    }
}

/** Writes each pixel's hash. **/
extern "C" __global__ void moya_hash(const v3d::moya::tracing::launches::Hashes * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        params->hashes[(at.y * params->width) + at.x] = v3d::moya::tracing::launches::hashOf(at);
    }
}
