/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/view/Tracing.h>

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/cpu/Geometry.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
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

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::view {

namespace {

/** The width of the image a list of rays is laid over, so a launch reaches each. **/
constexpr std::uint32_t kRow = 256;

template <typename T>
boost::shared_ptr<device::Buffer> uploaded(device::Device & device, const std::vector<T> & values) {
    const std::size_t bytes = values.size() * sizeof(T);
    auto buffer = device.allocate(bytes);
    device.upload(*buffer, values.data(), bytes);
    return buffer;
}

/**
 * Traces a list of rays through one traversal, writing each one's hits at its place in out.
 * Returns why the CPU device's library cannot be used when the hierarchy is traced through.
 **/
std::expected<void, v3d::type::Failure> traceList(device::CpuDevice & device, const Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays,
    const std::vector<std::size_t> & places, Traced & out) {
    const auto input = uploaded(device, rays);
    const auto nearest = device.allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = device.allocate(rays.size() * sizeof(std::uint32_t));
    const auto width = static_cast<std::uint32_t>(std::min<std::size_t>(rays.size(), kRow));
    const auto height = static_cast<std::uint32_t>((rays.size() + width - 1) / width);
    const kernel::Array<kernel::geometry::Ray> rayArray = device::view<kernel::geometry::Ray>(*input);
    const kernel::Array<kernel::geometry::Hit> nearestArray = device::view<kernel::geometry::Hit>(*nearest);
    const kernel::Array<std::uint32_t> anyArray = device::view<std::uint32_t>(*any);
    if (tracing.tracer() == Tracer::Hierarchy) {
        const std::expected<device::cpu::Module, v3d::type::Failure> module = device.module();
        if (!module) {
            return std::unexpected(module.error());
        }
        const device::cpu::TraceParams params { .traversal = tracing.hierarchy(), .rays = rayArray, .nearest = nearestArray, .any = anyArray,
            .width = width };
        device.launch(width, height, params, module->trace);
    } else {
        const kernel::geometry::TraceRays<kernel::geometry::BruteForce> params { .traversal = tracing.bruteForce(), .rays = rayArray,
            .nearest = nearestArray, .any = anyArray, .width = width };
        device.launch(width, height, params, &kernel::geometry::traceRays<kernel::geometry::BruteForce>);
    }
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

Tracing::Tracing(device::CpuDevice & device, const geometry::Prototypes & prototypes, Tracer tracer, float time) :
    tracer_(tracer), world_(std::in_place, device, geometry::flatten(prototypes, time)) {
    if (tracer == Tracer::Hierarchy) {
        upload(device, prototypes, accel::assemble(device, prototypes));
    }
}

Tracing::Tracing(device::CpuDevice & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly) :
    tracer_(Tracer::Hierarchy) {
    upload(device, prototypes, assembly);
}

void Tracing::upload(device::CpuDevice & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly) {
    std::vector<device::cpu::Geometry> geometries;
    geometries.reserve(prototypes.geometries.size());
    for (const geometry::Geometry & geometry : prototypes.geometries) {
        geometries.push_back(
            device::cpu::Geometry { .form = geometry.form, .points = geometry.points, .widths = geometry.widths, .quadric = geometry.quadric,
            .controls = geometry.controls,
            .ends = geometry.ends });
    }
    nodes_ = uploaded(device, assembly.nodes);
    motionNodes_ = uploaded(device, assembly.motionNodes);
    references_ = uploaded(device, assembly.references);
    points_ = uploaded(device, prototypes.points);
    times_ = uploaded(device, prototypes.times);
    widths_ = uploaded(device, prototypes.widths);
    quadrics_ = uploaded(device, prototypes.quadrics);
    controls_ = uploaded(device, prototypes.controls);
    ends_ = uploaded(device, prototypes.ends);
    geometries_ = uploaded(device, geometries);
    keys_ = uploaded(device, assembly.keys);
    instances_ = uploaded(device, assembly.instances);
    worldRoot_ = assembly.world;
    open_ = prototypes.open;
    close_ = prototypes.close;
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

kernel::geometry::BruteForce Tracing::bruteForce() const {
    return kernel::geometry::BruteForce { .placed = world().view() };
}

device::cpu::Traversal Tracing::hierarchy() const {
    if (!nodes_) {
        return {};
    }
    return device::cpu::Traversal { .nodes = device::view<device::cpu::Node>(*nodes_),
        .motionNodes = device::view<device::cpu::MotionNode>(*motionNodes_),
        .references = device::view<std::uint32_t>(*references_),
        .points = device::view<glm::vec3>(*points_),
        .widths = device::view<float>(*widths_),
        .quadrics = device::view<kernel::geometry::primitive::Quadric>(*quadrics_),
        .controls = device::view<glm::vec4>(*controls_),
        .ends = device::view<std::uint32_t>(*ends_),
        .times = device::view<float>(*times_),
        .geometries = device::view<device::cpu::Geometry>(*geometries_),
        .keys = device::view<kernel::geometry::Key>(*keys_),
        .instances = device::view<device::cpu::Instance>(*instances_),
        .world = worldRoot_.node,
        .worldMoving = worldRoot_.moving ? 1U : 0U,
        .open = open_,
        .close = close_ };
}

std::expected<Traced, v3d::type::Failure> trace(device::CpuDevice & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly,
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

std::expected<Traced, v3d::type::Failure> trace(device::CpuDevice & device, const Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays) {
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

std::expected<Traced, v3d::type::Failure> trace(device::CpuDevice & device, const geometry::Prototypes & prototypes,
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
