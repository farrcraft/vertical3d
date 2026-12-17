/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The programs the launch cases run, compiled by nvcc to OptiX-IR and never by the host's
// compiler.

#include <moya/libmoya/device/cuda/Program.h>
#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/support/gpu/programs/Launches.h>

#include <cstdint>

/** Counts each pixel once each time it runs. **/
MOYA_CUDA_PROGRAM(moya_count) {
    const v3d::moya::tracing::launches::Counts & params = v3d::moya::device::cuda::launched<v3d::moya::tracing::launches::Counts>();
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        params.counts[(at.y * params.width) + at.x] += 1;
    }
}

/** Writes each pixel's hash. **/
MOYA_CUDA_PROGRAM(moya_hash) {
    const v3d::moya::tracing::launches::Hashes & params = v3d::moya::device::cuda::launched<v3d::moya::tracing::launches::Hashes>();
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        params.hashes[(at.y * params.width) + at.x] = v3d::moya::tracing::launches::hashOf(at);
    }
}

/** Writes what the callable of the parameters answers for each pixel's index. **/
MOYA_CUDA_PROGRAM(moya_call) {
    const v3d::moya::tracing::launches::Calls & params = v3d::moya::device::cuda::launched<v3d::moya::tracing::launches::Calls>();
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        const std::uint32_t index = (at.y * params.width) + at.x;
        params.answers[index] = optixDirectCall<std::uint32_t, std::uint32_t>(params.callable, index);
    }
}
