/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuWork.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/ProfileParams.h>
#include <moya/libmoya/device/cpu/Tally.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/CpuTextures.h>
#include <moya/libmoya/device/CpuTraversal.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/view/HitView.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <stdexcept>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::moya::device {

namespace {

/** The CPU's own traversal, which is the only kind the CPU's work is given. **/
const CpuTraversal & ownOf(const Traversal & traversal) {
    return static_cast<const CpuTraversal &>(traversal);
}

/** The library's table, or a logic error for a device that is not ready. **/
cpu::Module moduleOf(CpuDevice & device) {
    const std::expected<cpu::Module, v3d::type::Failure> module = device.module();
    if (!module) {
        throw std::logic_error("kernel code was run on a CPU device whose library cannot be used: " + module.error().reason);
    }
    return *module;
}

};  // namespace

CpuWork::CpuWork(CpuDevice & device) : device_(device) {
}

std::expected<void, v3d::type::Failure> CpuWork::ready() {
    const std::expected<cpu::Module, v3d::type::Failure> module = device_.module();
    if (!module) {
        return std::unexpected(module.error());
    }
    return {};
}

bool CpuWork::paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
    const OslGroups & groups, const std::function<bool()> & stop) {
    const std::optional<cpu::Traversal> & hierarchy = ownOf(traversal).hierarchy();
    if (!hierarchy) {
        throw std::logic_error("the integrator runs through the hierarchy, not the brute-force traversal");
    }
    const cpu::Module module = moduleOf(device_);
    const cpu::PathParams params { inputs, *hierarchy, cpuTextures(textures, groups.cpu) };
    if (tallies_) {
        const cpu::ProfileParams profiled { .paths = params, .tallies = view<cpu::Tally>(*tallies_) };
        return device_.launch(size.x, size.y, profiled, module.profiled, stop);
    }
    return device_.launch(size.x, size.y, params, module.paths, stop);
}

void CpuWork::hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) {
    const CpuTraversal & own = ownOf(traversal);
    if (own.hierarchy()) {
        const cpu::HitParams params { .pixels = inputs.pixels,
            .channels = inputs.channels,
            .camera = inputs.camera,
            .traversal = *own.hierarchy(),
            .surfaces = inputs.surfaces,
            .time = inputs.time };
        device_.launch(size.x, size.y, params, moduleOf(device_).hits);
        return;
    }
    const kernel::view::HitView<kernel::geometry::BruteForce> params { .pixels = inputs.pixels,
        .channels = inputs.channels,
        .camera = inputs.camera,
        .traversal = *own.bruteForce(),
        .surfaces = inputs.surfaces,
        .time = inputs.time };
    device_.launch(size.x, size.y, params, &kernel::view::hits<kernel::geometry::BruteForce>);
}

void CpuWork::trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) {
    const CpuTraversal & own = ownOf(traversal);
    if (own.hierarchy()) {
        const cpu::TraceParams params { .traversal = *own.hierarchy(), .rays = inputs.rays, .nearest = inputs.nearest, .any = inputs.any, .width = inputs.width };
        device_.launch(size.x, size.y, params, moduleOf(device_).trace);
        return;
    }
    const kernel::geometry::TraceRays<kernel::geometry::BruteForce> params { .traversal = *own.bruteForce(),
        .rays = inputs.rays,
        .nearest = inputs.nearest,
        .any = inputs.any,
        .width = inputs.width };
    device_.launch(size.x, size.y, params, &kernel::geometry::traceRays<kernel::geometry::BruteForce>);
}

void CpuWork::resolve(glm::uvec2 size, const kernel::film::Resolving & inputs) {
    device_.launch(size.x, size.y, inputs, &kernel::film::resolve);
}

void CpuWork::count(glm::uvec2 size) {
    counted_ = static_cast<std::size_t>(size.x) * size.y;
    const std::vector<cpu::Tally> zeros(counted_);
    tallies_ = device_.allocate(counted_ * sizeof(cpu::Tally));
    device_.upload(*tallies_, zeros.data(), counted_ * sizeof(cpu::Tally));
}

std::optional<Work::Counts> CpuWork::counts() const {
    if (!tallies_) {
        return std::nullopt;
    }
    std::vector<cpu::Tally> tallies(counted_);
    device_.download(*tallies_, tallies.data(), counted_ * sizeof(cpu::Tally));
    Counts out;
    std::uint64_t traversing = 0;
    std::uint64_t programs = 0;
    std::uint64_t lookups = 0;
    std::uint64_t tracking = 0;
    std::uint64_t grids = 0;
    std::uint64_t hair = 0;
    std::uint64_t whole = 0;
    for (const cpu::Tally & tally : tallies) {
        out.nearest += tally.nearest;
        out.any += tally.any;
        traversing += tally.traversing;
        programs += tally.programs;
        lookups += tally.lookups;
        tracking += tally.tracking;
        grids += tally.grids;
        hair += tally.hair;
        whole += tally.whole;
    }
    const auto share = [whole](std::uint64_t part) {
        return whole == 0 ? 0.0 : static_cast<double>(part) / static_cast<double>(whole);
    };
    out.traversal = share(traversing);
    out.programs = share(programs);
    out.lookups = share(lookups);
    out.tracking = share(tracking);
    out.grids = share(grids);
    out.hair = share(hair);
    return out;
}

};  // namespace v3d::moya::device
