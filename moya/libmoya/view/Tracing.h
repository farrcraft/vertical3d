/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/accel/Root.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/view/Traced.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::view {

/** Which traversal rays are traced through. **/
enum class Tracer : std::uint8_t {
    /** The hierarchy, through the CPU device's library for its instruction set. **/
    Hierarchy,

    /** The brute-force traversal, which every other is checked against. **/
    BruteForce
};

/**
 * A scene's prototypes on a CPU device: their triangles placed in world space at a time, and the
 * hierarchy of each prototype when the hierarchy is traced through. One made from an assembly
 * holds the hierarchies alone. It reads the device's memory, so the device outlives it.
 **/
class Tracing final {
 public:
    /** @param time when the triangles are placed, for the brute-force traversal **/
    Tracing(device::CpuDevice & device, const geometry::Prototypes & prototypes, Tracer tracer, float time);

    /** The prototypes traced through an assembly built from them, with no placed triangles. **/
    Tracing(device::CpuDevice & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly);

    Tracer tracer() const;
    /**
     * The placed triangles.
     *
     * @throws std::logic_error for a tracing made from an assembly, which holds none
     **/
    const geometry::World & world() const;

    /**
     * The brute-force traversal over the placed triangles.
     *
     * @throws std::logic_error for a tracing made from an assembly, which holds none
     **/
    kernel::geometry::BruteForce bruteForce() const;

    /** The CPU's traversal over the hierarchies. Empty unless the hierarchy is traced through. **/
    device::cpu::Traversal hierarchy() const;

 private:
    /** Copies the prototypes and an assembly of their hierarchies to the device. **/
    void upload(device::CpuDevice & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly);

    Tracer tracer_;
    std::optional<geometry::World> world_;
    boost::shared_ptr<device::Buffer> nodes_;
    boost::shared_ptr<device::Buffer> motionNodes_;
    boost::shared_ptr<device::Buffer> references_;
    boost::shared_ptr<device::Buffer> points_;
    boost::shared_ptr<device::Buffer> times_;
    boost::shared_ptr<device::Buffer> widths_;
    boost::shared_ptr<device::Buffer> quadrics_;
    boost::shared_ptr<device::Buffer> controls_;
    boost::shared_ptr<device::Buffer> ends_;
    boost::shared_ptr<device::Buffer> geometries_;
    boost::shared_ptr<device::Buffer> keys_;
    boost::shared_ptr<device::Buffer> instances_;
    accel::Root worldRoot_;
    float open_ { 0.0F };
    float close_ { 0.0F };
};

/**
 * Traces each of a list of rays through a scene's prototypes, each at its own time. The
 * brute-force traversal places the scene again for each time a ray holds.
 *
 * @return the hits, or why the CPU device's library cannot be used when the hierarchy is asked for
 **/
[[nodiscard]] std::expected<Traced, v3d::type::Failure> trace(device::CpuDevice & device, const geometry::Prototypes & prototypes,
    const std::vector<kernel::geometry::Ray> & rays, Tracer tracer);

/**
 * Traces each of a list of rays, each at its own time, through the hierarchies of an assembly
 * built from a scene's prototypes.
 *
 * @return the hits, or why the CPU device's library cannot be used
 **/
[[nodiscard]] std::expected<Traced, v3d::type::Failure> trace(device::CpuDevice & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly,
    const std::vector<kernel::geometry::Ray> & rays);

/**
 * Traces each of a list of rays, each at its own time, through a tracing already on the device,
 * in one launch.
 *
 * @return the hits, or why the CPU device's library cannot be used when the hierarchy is traced
 *         through
 * @throws std::logic_error when the brute-force traversal is asked of a tracing that holds no
 *         placed triangles
 **/
[[nodiscard]] std::expected<Traced, v3d::type::Failure> trace(device::CpuDevice & device, const Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays);

};  // namespace v3d::moya::view
