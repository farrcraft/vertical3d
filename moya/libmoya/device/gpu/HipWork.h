/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/gpu/GpuWork.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/device/Work.h>

#include <cstdint>
#include <optional>

#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

class HipDevice;

/**
 * The HIP device's work. The hit view and traced rays run the device's kernels over whichever
 * traversal they are given, HIP RT's or the brute-force one. A pass of the integrator runs the GPU
 * layer's schedule through HIP RT's hierarchies, each stage a kernel of the device's code. A
 * counted pass's stages trace through hip::Counted.
 **/
class HipWork final : public GpuWork {
 public:
    explicit HipWork(HipDevice & device);

    void hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) override;

    void trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) override;

 protected:
    /** @throws std::logic_error when the traversal is not HIP RT's **/
    void tracing(const Traversal & traversal) override;

    void launch(const char * entry, glm::uvec2 grid, std::uint32_t items) override;

 private:
    HipDevice & device_;

    /** HIP RT's traversal the pass in progress traces through. **/
    std::optional<hip::Traversal> traversal_;
};

};  // namespace v3d::moya::device::gpu
