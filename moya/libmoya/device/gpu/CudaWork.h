/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/device/gpu/GpuWork.h>
#include <moya/libmoya/device/Work.h>

#include <cstdint>
#include <optional>

#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

class CudaDevice;

/**
 * The CUDA device's work. The hit view and traced rays run the device's programs over whichever
 * traversal they are given, OptiX's or the brute-force one. A pass of the integrator runs the GPU
 * layer's schedule through OptiX's structures, each stage a program of the device's module. A
 * counted pass's stages trace through cuda::Counted.
 **/
class CudaWork final : public GpuWork {
 public:
    explicit CudaWork(CudaDevice & device);

    void hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) override;

    void trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) override;

 protected:
    /** @throws std::logic_error when the traversal is not OptiX's **/
    void tracing(const Traversal & traversal) override;

    void launch(const char * entry, glm::uvec2 grid, std::uint32_t items) override;

 private:
    CudaDevice & device_;

    /** OptiX's traversal the pass in progress traces through. **/
    std::optional<cuda::DeviceTraversal> traversal_;
};

};  // namespace v3d::moya::device::gpu
