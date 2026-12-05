/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The CUDA device's programs, compiled by nvcc to OptiX-IR and never by the host's compiler. Each
// ray generation program runs one kernel function for each item of its launch's region. The hit
// view and traced rays trace through OptiX, and by brute force in programs whose names end in
// _brute. The stages of a pass are the GPU layer's list, each with its twin whose name ends in
// _counted, which traces through the same traversal and counts the rays it traces. The any-hit and
// intersection programs serve every ray traced through OptiX.

#include <moya/libmoya/device/cuda/Counted.h>
#include <moya/libmoya/device/cuda/Program.h>
#include <moya/libmoya/device/cuda/Tracing.h>
#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/stages/Params.h>
#include <moya/libmoya/device/gpu/stages/Staging.h>
#include <moya/libmoya/device/gpu/stages/Stages.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/view/HitView.h>

#include <cstdint>

namespace v3d::moya::device::cuda {

using Brute = kernel::geometry::BruteForce;
using Staged = gpu::stages::Params<DeviceTraversal>;
using Counting = gpu::stages::Params<Counted>;

};  // namespace v3d::moya::device::cuda

MOYA_CUDA_TRACING(v3d::moya::device::cuda::DeviceTraversal)

/** The hit view of each pixel. **/
MOYA_CUDA_PROGRAM(moya_hits) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        v3d::moya::kernel::view::hits(v3d::moya::device::cuda::launched<v3d::moya::kernel::view::HitView<v3d::moya::device::cuda::DeviceTraversal>>(), at);
    }
}

/** The hit view of each pixel, by brute force. **/
MOYA_CUDA_PROGRAM(moya_hits_brute) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        v3d::moya::kernel::view::hits(v3d::moya::device::cuda::launched<v3d::moya::kernel::view::HitView<v3d::moya::device::cuda::Brute>>(), at);
    }
}

/** A picture of a film, resolved for each pixel. **/
MOYA_CUDA_PROGRAM(moya_resolve) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        v3d::moya::kernel::film::resolve(v3d::moya::device::cuda::launched<v3d::moya::kernel::film::Resolving>(), at);
    }
}

/** Each ray of a list, traced to its nearest hit. **/
MOYA_CUDA_PROGRAM(moya_trace) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        v3d::moya::kernel::geometry::traceRays(
            v3d::moya::device::cuda::launched<v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::cuda::DeviceTraversal>>(), at);
    }
}

/** Each ray of a list, traced to its nearest hit by brute force. **/
MOYA_CUDA_PROGRAM(moya_trace_brute) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at)) {
        v3d::moya::kernel::geometry::traceRays(v3d::moya::device::cuda::launched<v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::cuda::Brute>>(), at);
    }
}

/**
 * A stage's program over OptiX's traversal, and its counted twin over the traversal that counts
 * its rays. Each runs the stage on every item of a list, in rows of the region.
 **/
#define MOYA_CUDA_STAGE(entry, stage)                                                                                                    \
    MOYA_CUDA_PROGRAM(entry) {                                                                                                           \
        const v3d::moya::device::cuda::Staged & stages = v3d::moya::device::cuda::launched<v3d::moya::device::cuda::Staged>();          \
        std::uint32_t at = 0;                                                                                                            \
        if (v3d::moya::device::gpu::stages::listed(v3d::moya::device::cuda::region(), stages.count, at)) {                               \
            v3d::moya::device::gpu::stages::stage(stages, at);                                                                           \
        }                                                                                                                                \
    }                                                                                                                                    \
    MOYA_CUDA_PROGRAM(entry##_counted) {                                                                                                 \
        const v3d::moya::device::cuda::Counting & stages = v3d::moya::device::cuda::launched<v3d::moya::device::cuda::Counting>();      \
        std::uint32_t at = 0;                                                                                                            \
        if (v3d::moya::device::gpu::stages::listed(v3d::moya::device::cuda::region(), stages.count, at)) {                               \
            v3d::moya::device::gpu::stages::stage(stages, at);                                                                           \
        }                                                                                                                                \
    }

MOYA_GPU_STAGES(MOYA_CUDA_STAGE)

#undef MOYA_CUDA_STAGE
