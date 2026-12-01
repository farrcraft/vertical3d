/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/HipWork.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/HipDevice.h>
#include <moya/libmoya/device/HipTraversal.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/view/HitView.h>

#include <expected>
#include <functional>
#include <optional>
#include <stdexcept>

#include <glm/vec2.hpp>

namespace v3d::moya::device {

namespace {

/** The HIP device's own traversal, which is the only kind its work is given. **/
const HipTraversal & ownOf(const Traversal & traversal) {
    return static_cast<const HipTraversal &>(traversal);
}

};  // namespace

HipWork::HipWork(HipDevice & device) : device_(device) {
}

std::expected<void, v3d::type::Failure> HipWork::ready() {
    return {};
}

bool HipWork::paths(glm::uvec2 /*size*/, const kernel::integrate::PathInputs & /*inputs*/, const Traversal & /*traversal*/,
    const texture::Textures & /*textures*/, const std::function<bool()> & /*stop*/) {
    throw std::logic_error("the integrator runs through the hierarchy, not the brute-force traversal");
}

void HipWork::hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) {
    const kernel::view::HitView<kernel::geometry::BruteForce> params { .pixels = inputs.pixels,
        .channels = inputs.channels,
        .camera = inputs.camera,
        .traversal = ownOf(traversal).bruteForce(),
        .surfaces = inputs.surfaces,
        .time = inputs.time };
    device_.launch(device_.kernels(), "moya_hits", size, params);
}

void HipWork::trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) {
    const kernel::geometry::TraceRays<kernel::geometry::BruteForce> params { .traversal = ownOf(traversal).bruteForce(),
        .rays = inputs.rays,
        .nearest = inputs.nearest,
        .any = inputs.any,
        .width = inputs.width };
    device_.launch(device_.kernels(), "moya_trace", size, params);
}

void HipWork::count(glm::uvec2 /*size*/) {
}

std::optional<Work::Counts> HipWork::counts() const {
    return std::nullopt;
}

};  // namespace v3d::moya::device
