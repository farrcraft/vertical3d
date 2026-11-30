/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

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

 private:
    std::optional<cpu::Traversal> hierarchy_;
    std::optional<kernel::geometry::BruteForce> bruteForce_;
    boost::shared_ptr<Buffer> nodes_;
    boost::shared_ptr<Buffer> motionNodes_;
    boost::shared_ptr<Buffer> references_;
    boost::shared_ptr<Buffer> points_;
    boost::shared_ptr<Buffer> times_;
    boost::shared_ptr<Buffer> widths_;
    boost::shared_ptr<Buffer> quadrics_;
    boost::shared_ptr<Buffer> controls_;
    boost::shared_ptr<Buffer> ends_;
    boost::shared_ptr<Buffer> geometries_;
    boost::shared_ptr<Buffer> keys_;
    boost::shared_ptr<Buffer> instances_;
};

};  // namespace v3d::moya::device
