/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/HeldPrimitives.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>

#include <functional>
#include <optional>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::accel {
struct Assembly;
};  // namespace v3d::moya::accel

namespace v3d::moya::geometry {
struct Prototypes;
class World;
};  // namespace v3d::moya::geometry

namespace v3d::moya::device {

class CpuDevice;
class Device;

/**
 * The CPU's traversal of a scene: either the hierarchies of an assembly, copied into the CPU's
 * memory in the eight-wide layout its libraries traverse, or the brute-force traversal of
 * triangles already placed in it.
 **/
class CpuTraversal final : public Traversal {
 public:
    /** Copies the prototypes and an assembly of their hierarchies into the device's memory. **/
    CpuTraversal(Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly);

    /** The brute-force traversal of placed triangles, which outlive it. **/
    explicit CpuTraversal(const geometry::World & world);

    /** The traversal of the hierarchies, or nothing for the brute-force traversal. **/
    const std::optional<cpu::Traversal> & hierarchy() const {
        return hierarchy_;
    }

    /** The brute-force traversal, or nothing for the hierarchies. **/
    const std::optional<kernel::geometry::BruteForce> & bruteForce() const {
        return bruteForce_;
    }

    /**
     * The nearest surface a ray meets on the host, with every surface solid: through the device's
     * library for the hierarchies, and directly for the brute-force traversal. Valid while this
     * and the device live.
     *
     * @return the tracer, or empty when the device's library cannot be used
     **/
    std::function<kernel::geometry::Hit(const kernel::geometry::Ray &)> nearest(CpuDevice & device) const;

 private:
    std::optional<cpu::Traversal> hierarchy_;
    std::optional<kernel::geometry::BruteForce> bruteForce_;
    boost::shared_ptr<Buffer> nodes_;
    boost::shared_ptr<Buffer> motionNodes_;
    boost::shared_ptr<Buffer> references_;
    std::optional<HeldPrimitives> primitives_;
    boost::shared_ptr<Buffer> keys_;
    boost::shared_ptr<Buffer> instances_;
};

};  // namespace v3d::moya::device
