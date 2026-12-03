/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The HIP device's kernels, compiled by ROCm's clang as HIP and never by the host's compiler, and
// linked with HIP RT's device code. Each entry runs one kernel function for each item of a region.
// The stages read textures through the device's pool of pages. An entry whose name ends in _brute
// traces through the brute-force traversal, and every other through HIP RT. Each stage of a pass
// has a twin whose name ends in _counted, which a counted render runs: it traces through the same
// traversal, and counts the rays it traces.

#include <hip/hip_runtime.h>

#include <moya/libmoya/device/hip/Counted.h>
#include <moya/libmoya/device/hip/Entry.h>
#include <moya/libmoya/device/hip/Region.h>
#include <moya/libmoya/device/hip/stages/Params.h>
#include <moya/libmoya/device/hip/stages/Staging.h>
#include <moya/libmoya/device/hip/Tracing.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/Paths.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/view/HitView.h>

namespace v3d::moya::device::hip {

using Brute = kernel::geometry::BruteForce;
using Staged = stages::Params<Traversal>;
using Counting = stages::Params<Counted>;

/** The generate stage of each path of a wave. **/
template <kernel::geometry::Traversal T>
__device__ void generate(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::generated(stages, at);
    }
}

/** The generate stage of each path of a wave's list to generate again. **/
template <kernel::geometry::Traversal T>
__device__ void generateAgain(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::generated(stages, stages.wave.again[at]);
    }
}

/** The intersect stage of each path of a wave's list to intersect. **/
template <kernel::geometry::Traversal T>
__device__ void intersectPaths(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::staged(stages, stages.wave.intersecting, at,
            [](const auto & paths, auto & state) { return kernel::integrate::intersect(paths, state); });
    }
}

/** The medium stage of each path of a wave's list. **/
template <kernel::geometry::Traversal T>
__device__ void shadeMedium(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::staged(stages, stages::kMediumList, at,
            [](const auto & paths, auto & state) { return kernel::integrate::shadeMedium(paths, state); });
    }
}

/** The surface stage of each path of a wave's list: the surface list, or the sorted one. **/
template <kernel::geometry::Traversal T>
__device__ void shadeSurface(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::staged(stages, stages.wave.shading, at,
            [](const auto & paths, auto & state) { return kernel::integrate::shadeSurface(paths, state); });
    }
}

/** Where each of a wave's buckets starts in the sorted list, summed by one thread. **/
template <kernel::geometry::Traversal T>
__device__ void sortSum(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::summed(stages);
    }
}

/** Each path of a wave's surface list, placed in the sorted list by its bucket. **/
template <kernel::geometry::Traversal T>
__device__ void sortPaths(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::sorted(stages, at);
    }
}

/** The leave stage of each path of a wave's list. **/
template <kernel::geometry::Traversal T>
__device__ void leaveScene(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::staged(stages, stages::kLeaveList, at,
            [](const auto & paths, auto & state) { return kernel::integrate::leaveScene(paths, state); });
    }
}

/** The shadow stage of each of a wave's shadow rays. **/
template <kernel::geometry::Traversal T>
__device__ void shadow(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::shadowed(stages, at);
    }
}

/** The accumulate stage of each pixel of a wave. **/
template <kernel::geometry::Traversal T>
__device__ void accumulate(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::accumulated(stages, at);
    }
}

/** Each record of what a camera sample covers, emptied before a pass's waves. **/
template <kernel::geometry::Traversal T>
__device__ void uncover(const stages::Params<T> & stages, Region region) {
    std::uint32_t at = 0;
    if (stages::listed(region, stages.count, at)) {
        stages::uncovered(stages, at);
    }
}

};  // namespace v3d::moya::device::hip

/** The hit view of each pixel. **/
extern "C" __global__ void moya_hits(const v3d::moya::kernel::view::HitView<v3d::moya::device::hip::Traversal> * view, v3d::moya::device::hip::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::hip::item(region, at)) {
        v3d::moya::kernel::view::hits(*view, at);
    }
}

/** The hit view of each pixel, by brute force. **/
extern "C" __global__ void moya_hits_brute(const v3d::moya::kernel::view::HitView<v3d::moya::device::hip::Brute> * view, v3d::moya::device::hip::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::hip::item(region, at)) {
        v3d::moya::kernel::view::hits(*view, at);
    }
}

/** A picture of a film, resolved for each pixel. **/
extern "C" __global__ void moya_resolve(const v3d::moya::kernel::film::Resolving * params, v3d::moya::device::hip::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::hip::item(region, at)) {
        v3d::moya::kernel::film::resolve(*params, at);
    }
}

/** Each ray of a list, traced to its nearest hit. **/
extern "C" __global__ void moya_trace(const v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::hip::Traversal> * params, v3d::moya::device::hip::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::hip::item(region, at)) {
        v3d::moya::kernel::geometry::traceRays(*params, at);
    }
}

/** Each ray of a list, traced to its nearest hit by brute force. **/
extern "C" __global__ void moya_trace_brute(const v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::hip::Brute> * params, v3d::moya::device::hip::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::hip::item(region, at)) {
        v3d::moya::kernel::geometry::traceRays(*params, at);
    }
}

/** The generate stage of each path of a wave. **/
extern "C" __global__ void moya_generate(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::generate(*stages, region);
}

/** As moya_generate, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_generate_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::generate(*stages, region);
}

/** The generate stage of each path of a wave's list to generate again. **/
extern "C" __global__ void moya_generate_again(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::generateAgain(*stages, region);
}

/** As moya_generate_again, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_generate_again_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::generateAgain(*stages, region);
}

/** The intersect stage of each path of a wave's list to intersect. **/
extern "C" __global__ void moya_intersect(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::intersectPaths(*stages, region);
}

/** As moya_intersect, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_intersect_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::intersectPaths(*stages, region);
}

/** The medium stage of each path of a wave's list. **/
extern "C" __global__ void moya_shade_medium(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::shadeMedium(*stages, region);
}

/** As moya_shade_medium, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_shade_medium_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::shadeMedium(*stages, region);
}

/** The surface stage of each path of a wave's list: the surface list, or the sorted one. **/
extern "C" __global__ void moya_shade_surface(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::shadeSurface(*stages, region);
}

/** As moya_shade_surface, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_shade_surface_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::shadeSurface(*stages, region);
}

/** Where each of a wave's buckets starts in the sorted list, summed by one thread. **/
extern "C" __global__ void moya_sort_sum(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::sortSum(*stages, region);
}

/** As moya_sort_sum, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_sort_sum_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::sortSum(*stages, region);
}

/** Each path of a wave's surface list, placed in the sorted list by its bucket. **/
extern "C" __global__ void moya_sort(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::sortPaths(*stages, region);
}

/** As moya_sort, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_sort_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::sortPaths(*stages, region);
}

/** The leave stage of each path of a wave's list. **/
extern "C" __global__ void moya_leave_scene(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::leaveScene(*stages, region);
}

/** As moya_leave_scene, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_leave_scene_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::leaveScene(*stages, region);
}

/** The shadow stage of each of a wave's shadow rays. **/
extern "C" __global__ void moya_shadow(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::shadow(*stages, region);
}

/** As moya_shadow, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_shadow_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::shadow(*stages, region);
}

/** The accumulate stage of each pixel of a wave. **/
extern "C" __global__ void moya_accumulate(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::accumulate(*stages, region);
}

/** As moya_accumulate, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_accumulate_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::accumulate(*stages, region);
}

/** Each record of what a camera sample covers, emptied before a pass's waves. **/
extern "C" __global__ void moya_uncover(const v3d::moya::device::hip::Staged * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::uncover(*stages, region);
}

/** As moya_uncover, over the counted traversal of a counted render. **/
extern "C" __global__ void moya_uncover_counted(const v3d::moya::device::hip::Counting * stages, v3d::moya::device::hip::Region region) {
    v3d::moya::device::hip::uncover(*stages, region);
}
