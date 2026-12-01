/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The HIP device's kernels, compiled by ROCm's clang as HIP and never by the host's compiler. Each
// entry runs one kernel function for the item its thread is given, over moya's own traversal and
// a texture access that reads no texture.

#include <hip/hip_runtime.h>

#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/Paths.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/texture/Untextured.h>
#include <moya/libmoya/kernel/view/HitView.h>

namespace v3d::moya::device::hip {

using Traversal = kernel::geometry::BruteForce;
using Texels = kernel::texture::Untextured;

/** The item a thread runs: its place in the grid of blocks launched over the image. **/
__device__ inline kernel::Item item() {
    return kernel::Item { .x = (blockIdx.x * blockDim.x) + threadIdx.x, .y = (blockIdx.y * blockDim.y) + threadIdx.y };
}

};  // namespace v3d::moya::device::hip

/** The path tracer's samples of one pixel. **/
extern "C" __global__ void moya_paths(const v3d::moya::kernel::integrate::Paths<v3d::moya::device::hip::Traversal, v3d::moya::device::hip::Texels> * params) {
    v3d::moya::kernel::integrate::paths(*params, v3d::moya::device::hip::item());
}

/** The hit view of one pixel. **/
extern "C" __global__ void moya_hits(const v3d::moya::kernel::view::HitView<v3d::moya::device::hip::Traversal> * view) {
    v3d::moya::kernel::view::hits(*view, v3d::moya::device::hip::item());
}

/** One ray of a list, traced to its nearest hit. **/
extern "C" __global__ void moya_trace(const v3d::moya::kernel::geometry::TraceRays<v3d::moya::device::hip::Traversal> * params) {
    v3d::moya::kernel::geometry::traceRays(*params, v3d::moya::device::hip::item());
}
