/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/gpu/GpuWork.h>
#include <moya/libmoya/device/Work.h>

#include <cstdint>

#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

class CudaDevice;

/**
 * The CUDA device's work. The hit view and traced rays run the device's programs over whichever
 * traversal they are given, OptiX's or the brute-force one. The stages of a pass do not yet run
 * through OptiX's traversal, so the work runs no pass.
 **/
class CudaWork final : public GpuWork {
 public:
    explicit CudaWork(CudaDevice & device);

    void hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) override;

    void trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) override;

 protected:
    /** @throws std::logic_error always, since the stages do not run through OptiX's traversal **/
    void tracing(const Traversal & traversal) override;

    /** @throws std::logic_error always, since no pass takes a traversal to run its stages over **/
    void launch(const char * entry, glm::uvec2 grid, std::uint32_t items) override;

 private:
    CudaDevice & device_;
};

};  // namespace v3d::moya::device::gpu
