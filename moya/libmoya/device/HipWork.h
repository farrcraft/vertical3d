/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>

#include <expected>
#include <functional>
#include <optional>

#include <glm/vec2.hpp>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device {

class HipDevice;

/**
 * The HIP device's work. The hit view and traced rays run the device's kernels over whichever
 * traversal they are given, HIP RT's or the brute-force one. The HIP device does not run the
 * integrator, and counts nothing, so counts() gives nothing.
 **/
class HipWork final : public Work {
 public:
    explicit HipWork(HipDevice & device);

    /** A HIP device is opened on a GPU that runs its kernels, so its work is always ready. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> ready() override;

    /** @throws std::logic_error always, since the HIP device does not run the integrator **/
    bool paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
        const std::function<bool()> & stop) override;

    void hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) override;

    void trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) override;

    void count(glm::uvec2 size) override;

    std::optional<Counts> counts() const override;

 private:
    HipDevice & device_;
};

};  // namespace v3d::moya::device
