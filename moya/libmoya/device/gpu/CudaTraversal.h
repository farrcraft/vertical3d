/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/Traversal.h>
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

namespace v3d::moya::device::gpu {

class CudaDevice;
struct CudaLayout;

/**
 * The CUDA device's traversal of a scene: either OptiX's acceleration structures of its
 * prototypes, built on the GPU as cuda::Traversal says, or the brute-force traversal of triangles
 * placed on the GPU.
 *
 * Structures built after an earlier traversal of the same scene keep each of its geometries and
 * scenes that nothing touched. They refit a mesh whose points alone moved when both were built
 * for updating, as CudaLayout says, and build the rest. The prototypes, a moving mesh's points
 * at its keys and the table of instances are copied whole each time.
 **/
class CudaTraversal final : public Traversal {
 public:
    /**
     * Copies the prototypes into the GPU's memory and builds OptiX's structures of them, keeping
     * or refitting what it may of an earlier traversal's.
     *
     * @param earlier the CUDA device's traversal built before, of the same scene, or null. A mesh
     *                refit in place changes its structures, so it is not traced again.
     * @param rebuilt the scene's index of each geometry whose hierarchy was built again since
     * @throws std::runtime_error when OptiX does not build them
     **/
    CudaTraversal(CudaDevice & device, const geometry::Prototypes & prototypes, const CudaTraversal * earlier, std::span<const std::uint32_t> rebuilt);

    /** The brute-force traversal of placed triangles, which outlive it. **/
    explicit CudaTraversal(const kernel::geometry::BruteForce & bruteForce);

    ~CudaTraversal() override;

    /** OptiX's traversal, or nothing for the brute-force traversal. **/
    const std::optional<cuda::DeviceTraversal> & structures() const {
        return structures_;
    }

    /** The brute-force traversal, or nothing for OptiX's. **/
    const std::optional<kernel::geometry::BruteForce> & bruteForce() const {
        return bruteForce_;
    }

    /** How many of OptiX's geometries were built for this traversal, neither kept nor refit. **/
    std::uint32_t builtGeometries() const;

    /** How many of OptiX's meshes were refit in place for this traversal. **/
    std::uint32_t updatedGeometries() const;

    /** How many of OptiX's scenes were built for this traversal, not kept. **/
    std::uint32_t builtScenes() const;

 private:
    std::optional<cuda::DeviceTraversal> structures_;
    std::optional<kernel::geometry::BruteForce> bruteForce_;
    std::optional<HeldPrimitives> primitives_;
    boost::shared_ptr<cuda::Structures> built_;

    /** What the structures were built from, without the boxes, for a traversal built after. **/
    std::unique_ptr<CudaLayout> layout_;
    boost::shared_ptr<Buffer> placings_;
    boost::shared_ptr<Buffer> moving_;
};

};  // namespace v3d::moya::device::gpu
