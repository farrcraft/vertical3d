/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/HipWork.h>

#include <moya/libmoya/device/gpu/GpuWork.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/gpu/HipTraversal.h>
#include <moya/libmoya/device/hip/Counted.h>
#include <moya/libmoya/device/hip/Traversal.h>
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

/** The HIP device's own traversal, which is the only kind its work is given. **/
const HipTraversal & ownOf(const Traversal & traversal) {
    return static_cast<const HipTraversal &>(traversal);
}

};  // namespace

HipWork::HipWork(HipDevice & device) : GpuWork(device), device_(device) {
}

void HipWork::tracing(const Traversal & traversal) {
    const HipTraversal & own = ownOf(traversal);
    if (!own.hierarchy()) {
        throw std::logic_error("the HIP device integrates only through HIP RT's hierarchies");
    }
    traversal_ = *own.hierarchy();
}

void HipWork::launch(const char * entry, glm::uvec2 grid, std::uint32_t items) {
    if (counting()) {
        device_.launch(device_.kernels(), entry, grid, params(hip::Counted { .traversal = *traversal_, .rays = rays() }, items));
        return;
    }
    device_.launch(device_.kernels(), entry, grid, params(*traversal_, items));
}

void HipWork::hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) {
    const HipTraversal & own = ownOf(traversal);
    if (own.hierarchy()) {
        const kernel::view::HitView<hip::Traversal> params { .pixels = inputs.pixels,
            .channels = inputs.channels,
            .camera = inputs.camera,
            .traversal = *own.hierarchy(),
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

void HipWork::trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) {
    const HipTraversal & own = ownOf(traversal);
    if (own.hierarchy()) {
        const kernel::geometry::TraceRays<hip::Traversal> params { .traversal = *own.hierarchy(),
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
