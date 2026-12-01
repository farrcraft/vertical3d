/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Earlier.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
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
    /** The hierarchy, through the device's own traversal of it. **/
    Hierarchy,

    /** The brute-force traversal, which every other is checked against. **/
    BruteForce
};

/**
 * A scene's prototypes on a device: their triangles placed in world space at a time, and the
 * device's traversal, of the hierarchies or of the placed triangles. One made from an assembly
 * holds the hierarchies alone. It reads the device's memory, so the device outlives it.
 **/
class Tracing final {
 public:
    /** @param time when the triangles are placed, for the brute-force traversal **/
    Tracing(device::Device & device, const geometry::Prototypes & prototypes, Tracer tracer, float time);

    /** The prototypes traced through an assembly built from them, with no placed triangles. **/
    Tracing(device::Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly);

    /**
     * The prototypes traced through an assembly built from them, keeping what the device may of
     * an earlier traversal of the same scene, as Device::traversal() says.
     **/
    Tracing(device::Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const device::Earlier & earlier);

    Tracer tracer() const;
    /**
     * The placed triangles.
     *
     * @throws std::logic_error for a tracing made from an assembly, which holds none
     **/
    const geometry::World & world() const;

    /** The device's traversal, of the hierarchies or the placed triangles as the tracer says. **/
    const device::Traversal & traversal() const {
        return *traversal_;
    }

 private:
    Tracer tracer_;
    std::optional<geometry::World> world_;
    boost::shared_ptr<device::Traversal> traversal_;
};

/**
 * Traces each of a list of rays through a scene's prototypes, each at its own time. The
 * brute-force traversal places the scene again for each time a ray holds.
 *
 * @return the hits, or why the device cannot run kernel code when the hierarchy is asked for
 **/
[[nodiscard]] std::expected<Traced, v3d::type::Failure> trace(device::Device & device, const geometry::Prototypes & prototypes,
    const std::vector<kernel::geometry::Ray> & rays, Tracer tracer);

/**
 * Traces each of a list of rays, each at its own time, through the hierarchies of an assembly
 * built from a scene's prototypes.
 *
 * @return the hits, or why the device cannot run kernel code
 **/
[[nodiscard]] std::expected<Traced, v3d::type::Failure> trace(device::Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly,
    const std::vector<kernel::geometry::Ray> & rays);

/**
 * Traces each of a list of rays, each at its own time, through a tracing already on the device,
 * in one launch.
 *
 * @return the hits, or why the device cannot run kernel code when the hierarchy is traced
 *         through
 * @throws std::logic_error when the brute-force traversal is asked of a tracing that holds no
 *         placed triangles
 **/
[[nodiscard]] std::expected<Traced, v3d::type::Failure> trace(device::Device & device, const Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays);

};  // namespace v3d::moya::view
