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

#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::geometry {
struct Prototypes;
};  // namespace v3d::moya::geometry

namespace v3d::moya::device::gpu::internal {
struct HipLayout;
};  // namespace v3d::moya::device::gpu::internal

namespace v3d::moya::device::gpu {

class HipDevice;

/**
 * The HIP device's traversal of a scene: either HIP RT's hierarchies of its prototypes, built on
 * the GPU as hip::Traversal says, or the brute-force traversal of triangles placed on the GPU.
 *
 * Hierarchies built after an earlier traversal of the same scene keep each of its geometries and
 * scenes that nothing touched, as internal::HipLayout says, and build the rest. The prototypes
 * are copied whole each time.
 **/
class HipTraversal final : public Traversal {
 public:
    /**
     * Copies the prototypes into the GPU's memory and builds HIP RT's hierarchies of them.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    HipTraversal(HipDevice & device, const geometry::Prototypes & prototypes);

    /**
     * Copies the prototypes into the GPU's memory and builds HIP RT's hierarchies of them, keeping
     * what it may of an earlier traversal's.
     *
     * @param earlier HIP RT's traversal built before, of the same scene, or null
     * @param rebuilt the scene's index of each geometry whose hierarchy was built again since
     * @throws std::runtime_error when HIP RT does not build them
     **/
    HipTraversal(HipDevice & device, const geometry::Prototypes & prototypes, const HipTraversal * earlier, std::span<const std::uint32_t> rebuilt);

    /** The brute-force traversal of placed triangles, which outlive it. **/
    explicit HipTraversal(const kernel::geometry::BruteForce & bruteForce);

    ~HipTraversal() override;

    /** HIP RT's traversal, or nothing for the brute-force traversal. **/
    const std::optional<hip::Traversal> & hierarchy() const {
        return hierarchy_;
    }

    /** The brute-force traversal, or nothing for HIP RT's. **/
    const std::optional<kernel::geometry::BruteForce> & bruteForce() const {
        return bruteForce_;
    }

    /** How many of HIP RT's geometries were built for this traversal, not kept. **/
    std::uint32_t builtGeometries() const;

    /** How many of HIP RT's scenes were built for this traversal, not kept. **/
    std::uint32_t builtScenes() const;

 private:
    std::optional<hip::Traversal> hierarchy_;
    std::optional<kernel::geometry::BruteForce> bruteForce_;
    std::optional<HeldPrimitives> primitives_;
    boost::shared_ptr<const hip::Hierarchies> hierarchies_;

    /** What the hierarchies were built from, without the boxes, for a traversal built after. **/
    std::unique_ptr<internal::HipLayout> layout_;
    boost::shared_ptr<Buffer> scenes_;
    boost::shared_ptr<Buffer> slots_;
};

};  // namespace v3d::moya::device::gpu
