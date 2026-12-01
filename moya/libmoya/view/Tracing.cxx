/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/view/Tracing.h>

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Earlier.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/view/Traced.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::view {

namespace {

/** The width of the image a list of rays is laid over, so a launch reaches each. **/
constexpr std::uint32_t kRow = 256;

/**
 * Traces a list of rays through one traversal, writing each one's hits at its place in out.
 * Returns why the device cannot run kernel code when the hierarchy is traced through.
 **/
std::expected<void, v3d::type::Failure> traceList(device::Device & device, const Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays,
    const std::vector<std::size_t> & places, Traced & out) {
    const boost::shared_ptr<device::Work> work = device.work();
    if (tracing.tracer() == Tracer::Hierarchy) {
        if (std::expected<void, v3d::type::Failure> ready = work->ready(); !ready) {
            return ready;
        }
    }
    const auto input = device::uploaded(device, rays);
    const auto nearest = device.allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = device.allocate(rays.size() * sizeof(std::uint32_t));
    const auto width = static_cast<std::uint32_t>(std::min<std::size_t>(rays.size(), kRow));
    const auto height = static_cast<std::uint32_t>((rays.size() + width - 1) / width);
    const device::Work::RayInputs inputs { .rays = device::view<kernel::geometry::Ray>(*input),
        .nearest = device::view<kernel::geometry::Hit>(*nearest),
        .any = device::view<std::uint32_t>(*any),
        .width = width };
    work->trace(glm::uvec2 { width, height }, inputs, tracing.traversal());
    std::vector<kernel::geometry::Hit> hits(rays.size());
    device.download(*nearest, hits.data(), rays.size() * sizeof(kernel::geometry::Hit));
    std::vector<std::uint32_t> flags(rays.size());
    device.download(*any, flags.data(), rays.size() * sizeof(std::uint32_t));
    for (std::size_t i = 0; i < rays.size(); ++i) {
        out.nearest[places[i]] = hits[i];
        out.any[places[i]] = flags[i] != 0U;
    }
    return {};
}

};  // namespace

Tracing::Tracing(device::Device & device, const geometry::Prototypes & prototypes, Tracer tracer, float time) :
    tracer_(tracer), world_(std::in_place, device, geometry::flatten(prototypes, time)) {
    traversal_ = tracer == Tracer::Hierarchy ? device.traversal(prototypes, accel::assemble(device.host(), prototypes)) : device.bruteForce(*world_);
}

Tracing::Tracing(device::Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly) :
    tracer_(Tracer::Hierarchy), traversal_(device.traversal(prototypes, assembly)) {
}

Tracing::Tracing(device::Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const device::Earlier & earlier) :
    tracer_(Tracer::Hierarchy), traversal_(device.traversal(prototypes, assembly, earlier)) {
}

Tracer Tracing::tracer() const {
    return tracer_;
}

const geometry::World & Tracing::world() const {
    if (!world_) {
        throw std::logic_error("a tracing made from an assembly holds no placed triangles");
    }
    return *world_;
}

std::expected<Traced, v3d::type::Failure> trace(device::Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly,
    const std::vector<kernel::geometry::Ray> & rays) {
    Traced out;
    if (rays.empty()) {
        return out;
    }
    out.nearest.resize(rays.size());
    out.any.resize(rays.size());
    std::vector<std::size_t> every(rays.size());
    for (std::size_t i = 0; i < rays.size(); ++i) {
        every[i] = i;
    }
    const Tracing tracing(device, prototypes, assembly);
    if (std::expected<void, v3d::type::Failure> traced = traceList(device, tracing, rays, every, out); !traced) {
        return std::unexpected(traced.error());
    }
    return out;
}

std::expected<Traced, v3d::type::Failure> trace(device::Device & device, const Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays) {
    Traced out;
    if (rays.empty()) {
        return out;
    }
    out.nearest.resize(rays.size());
    out.any.resize(rays.size());
    std::vector<std::size_t> every(rays.size());
    for (std::size_t i = 0; i < rays.size(); ++i) {
        every[i] = i;
    }
    if (std::expected<void, v3d::type::Failure> traced = traceList(device, tracing, rays, every, out); !traced) {
        return std::unexpected(traced.error());
    }
    return out;
}

std::expected<Traced, v3d::type::Failure> trace(device::Device & device, const geometry::Prototypes & prototypes,
    const std::vector<kernel::geometry::Ray> & rays, Tracer tracer) {
    Traced out;
    if (rays.empty()) {
        return out;
    }
    out.nearest.resize(rays.size());
    out.any.resize(rays.size());
    std::vector<std::size_t> every(rays.size());
    for (std::size_t i = 0; i < rays.size(); ++i) {
        every[i] = i;
    }
    if (tracer == Tracer::Hierarchy) {
        const Tracing tracing(device, prototypes, tracer, prototypes.open);
        if (std::expected<void, v3d::type::Failure> traced = traceList(device, tracing, rays, every, out); !traced) {
            return std::unexpected(traced.error());
        }
        return out;
    }
    // the brute-force traversal places the scene once for each time a ray is traced at
    std::map<float, std::vector<std::size_t>> byTime;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        byTime[geometry::heldTime(prototypes, rays[i].time)].push_back(i);
    }
    for (const auto & [time, places] : byTime) {
        std::vector<kernel::geometry::Ray> list;
        list.reserve(places.size());
        for (const std::size_t place : places) {
            list.push_back(rays[place]);
        }
        const Tracing tracing(device, prototypes, tracer, time);
        if (std::expected<void, v3d::type::Failure> traced = traceList(device, tracing, list, places, out); !traced) {
            return std::unexpected(traced.error());
        }
    }
    return out;
}

};  // namespace v3d::moya::view
