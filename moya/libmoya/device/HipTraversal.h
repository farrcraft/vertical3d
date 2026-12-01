/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/device/HeldPrimitives.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <optional>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::geometry {
struct Prototypes;
};  // namespace v3d::moya::geometry

namespace v3d::moya::device {

class HipDevice;

/**
 * The HIP device's traversal of a scene: either HIP RT's hierarchies of its prototypes, built on
 * the GPU as hip::Traversal says, or the brute-force traversal of triangles placed on the GPU.
 **/
class HipTraversal final : public Traversal {
 public:
    /**
     * Copies the prototypes into the GPU's memory and builds HIP RT's hierarchies of them.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    HipTraversal(HipDevice & device, const geometry::Prototypes & prototypes);

    /** The brute-force traversal of placed triangles, which outlive it. **/
    explicit HipTraversal(const kernel::geometry::BruteForce & bruteForce) : bruteForce_(bruteForce) {
    }

    /** HIP RT's traversal, or nothing for the brute-force traversal. **/
    const std::optional<hip::Traversal> & hierarchy() const {
        return hierarchy_;
    }

    /** The brute-force traversal, or nothing for HIP RT's. **/
    const std::optional<kernel::geometry::BruteForce> & bruteForce() const {
        return bruteForce_;
    }

 private:
    std::optional<hip::Traversal> hierarchy_;
    std::optional<kernel::geometry::BruteForce> bruteForce_;
    std::optional<HeldPrimitives> primitives_;
    boost::shared_ptr<const hip::Hierarchies> hierarchies_;
    boost::shared_ptr<Buffer> scenes_;
    boost::shared_ptr<Buffer> slots_;
};

};  // namespace v3d::moya::device
