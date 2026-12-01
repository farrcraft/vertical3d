/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The HIP device's kernels, compiled by ROCm's clang as HIP and never by the host's compiler, and
// linked with HIP RT's device code. Each entry runs one kernel function for each pixel of a region,
// with a texture access that reads no texture. An entry whose name ends in _brute traces through
// the brute-force traversal, and every other through HIP RT.

#include <hip/hip_runtime.h>

#include <moya/libmoya/device/hip/Entry.h>
#include <moya/libmoya/device/hip/Region.h>
#include <moya/libmoya/device/hip/Tracing.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/Paths.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/texture/Untextured.h>
#include <moya/libmoya/kernel/view/HitView.h>

namespace v3d::moya::device::hip {

using Brute = kernel::geometry::BruteForce;
using Texels = kernel::texture::Untextured;

};  // namespace v3d::moya::device::hip

/** The path tracer's samples of each pixel. **/
extern "C" __global__ void moya_paths(const v3d::moya::kernel::integrate::Paths<v3d::moya::device::hip::Traversal, v3d::moya::device::hip::Texels> * params,
    v3d::moya::device::hip::Region region) {
    v3d::moya::kernel::Item at;
    if (v3d::moya::device::hip::item(region, at)) {
        v3d::moya::kernel::integrate::paths(*params, at);
    }
}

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
