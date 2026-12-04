/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/CudaWork.h>

#include <moya/libmoya/device/cuda/Counted.h>
#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/device/gpu/CudaTraversal.h>
#include <moya/libmoya/device/gpu/GpuWork.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/view/HitView.h>

#include <cstdint>
#include <stdexcept>

#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

namespace {

/** The CUDA device's own traversal, which is the only kind its work is given. **/
const CudaTraversal & ownOf(const Traversal & traversal) {
    return static_cast<const CudaTraversal &>(traversal);
}

};  // namespace

CudaWork::CudaWork(CudaDevice & device) : GpuWork(device), device_(device) {
}

void CudaWork::tracing(const Traversal & traversal) {
    const CudaTraversal & own = ownOf(traversal);
    if (!own.structures()) {
        throw std::logic_error("the CUDA device integrates only through OptiX's structures");
    }
    traversal_ = *own.structures();
}

void CudaWork::launch(const char * entry, glm::uvec2 grid, std::uint32_t items) {
    if (counting()) {
        device_.launch(device_.kernels(), entry, grid, params(cuda::Counted { .traversal = *traversal_, .rays = rays() }, items));
        return;
    }
    device_.launch(device_.kernels(), entry, grid, params(*traversal_, items));
}

void CudaWork::hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) {
    const CudaTraversal & own = ownOf(traversal);
    if (own.structures()) {
        const kernel::view::HitView<cuda::DeviceTraversal> params { .pixels = inputs.pixels,
            .channels = inputs.channels,
            .camera = inputs.camera,
            .traversal = *own.structures(),
            .surfaces = inputs.surfaces,
            .time = inputs.time };
        device_.launch(device_.kernels(), "moya_hits", size, params);
        return;
    }
    const kernel::view::HitView<kernel::geometry::BruteForce> params { .pixels = inputs.pixels,
        .channels = inputs.channels,
        .camera = inputs.camera,
        .traversal = *own.bruteForce(),
        .surfaces = inputs.surfaces,
        .time = inputs.time };
    device_.launch(device_.kernels(), "moya_hits_brute", size, params);
}

void CudaWork::trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) {
    const CudaTraversal & own = ownOf(traversal);
    if (own.structures()) {
        const kernel::geometry::TraceRays<cuda::DeviceTraversal> params { .traversal = *own.structures(),
            .rays = inputs.rays,
            .nearest = inputs.nearest,
            .any = inputs.any,
            .width = inputs.width };
        device_.launch(device_.kernels(), "moya_trace", size, params);
        return;
    }
    const kernel::geometry::TraceRays<kernel::geometry::BruteForce> params { .traversal = *own.bruteForce(),
        .rays = inputs.rays,
        .nearest = inputs.nearest,
        .any = inputs.any,
        .width = inputs.width };
    device_.launch(device_.kernels(), "moya_trace_brute", size, params);
}

};  // namespace v3d::moya::device::gpu
