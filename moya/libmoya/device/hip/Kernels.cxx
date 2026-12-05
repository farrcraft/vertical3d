/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The HIP device's kernels, compiled by ROCm's clang as HIP and never by the host's compiler, and
// linked with HIP RT's device code. Each entry runs one kernel function for each item of a region.
// An entry whose name ends in _brute traces through the brute-force traversal, and every other
// through HIP RT. The stages of a pass are the GPU layer's list, each with its twin whose name ends
// in _counted, which traces through the same traversal and counts the rays it traces.

#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/stages/Params.h>
#include <moya/libmoya/device/gpu/stages/Staging.h>
#include <moya/libmoya/device/gpu/stages/Stages.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/device/hip/Counted.h>
#include <moya/libmoya/device/hip/Tracing.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/view/HitView.h>

#include <cstdint>

namespace v3d::moya::device::hip {

using Brute = kernel::geometry::BruteForce;
using Staged = gpu::stages::Params<Traversal>;
using Counting = gpu::stages::Params<Counted>;

};  // namespace v3d::moya::device::hip

/** The hit view of each pixel. **/
MOYA_GPU_ENTRY void moya_hits(const v3d::moya::kernel::view::HitView<v3d::moya::device::hip::Traversal> * view, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        v3d::moya::kernel::view::hits(*view, at);
    }
}

/** The hit view of each pixel, by brute force. **/
MOYA_GPU_ENTRY void moya_hits_brute(const v3d::moya::kernel::view::HitView<v3d::moya::device::hip::Brute> * view, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        v3d::moya::kernel::view::hits(*view, at);
    }
}

/** A picture of a film, resolved for each pixel. **/
MOYA_GPU_ENTRY void moya_resolve(const v3d::moya::kernel::film::Resolving * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        v3d::moya::kernel::film::resolve(*params, at);
    }
}

/** Each ray of a list, traced to its nearest hit. **/
MOYA_GPU_ENTRY void moya_trace(const v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::hip::Traversal> * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        v3d::moya::kernel::geometry::traceRays(*params, at);
    }
}

/** Each ray of a list, traced to its nearest hit by brute force. **/
MOYA_GPU_ENTRY void moya_trace_brute(const v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::hip::Brute> * params, v3d::moya::device::gpu::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::gpu::stages::item(region, at)) {
        v3d::moya::kernel::geometry::traceRays(*params, at);
    }
}

/**
 * A stage's entry over HIP RT's traversal, and its counted twin over the traversal that counts its
 * rays. Each runs the stage on every item of a list, in rows of the region.
 **/
#define MOYA_HIP_STAGE(entry, stage)                                                                                                     \
    MOYA_GPU_ENTRY void entry(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::gpu::Region region) {                   \
        std::uint32_t at = 0;                                                                                                            \
        if (v3d::moya::device::gpu::stages::listed(region, stages->count, at)) {                                                         \
            v3d::moya::device::gpu::stages::stage(*stages, at);                                                                          \
        }                                                                                                                                \
    }                                                                                                                                    \
    MOYA_GPU_ENTRY void entry##_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::gpu::Region region) {       \
        std::uint32_t at = 0;                                                                                                            \
        if (v3d::moya::device::gpu::stages::listed(region, stages->count, at)) {                                                         \
            v3d::moya::device::gpu::stages::stage(*stages, at);                                                                          \
        }                                                                                                                                \
    }

MOYA_GPU_STAGES(MOYA_HIP_STAGE)

#undef MOYA_HIP_STAGE
