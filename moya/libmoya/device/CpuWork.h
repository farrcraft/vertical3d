/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <optional>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device {

class CpuDevice;

/**
 * The CPU's work. The integrator runs fused, each pixel's samples one after another on one
 * thread, through the entry points of the library for the device's instruction set. The
 * brute-force traversal is launched straight from libmoya, since it needs no library.
 *
 * A counted pass runs the library's profiled entry point, which adds each pixel's rays and
 * time-stamp ticks to a tally of its own.
 **/
class CpuWork final : public Work {
 public:
    explicit CpuWork(CpuDevice & device);

    [[nodiscard]] std::expected<void, v3d::type::Failure> ready() override;

    /** @throws std::logic_error as Work says, or for a brute-force traversal **/
    bool paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
        const osl::Groups * groups, const std::function<bool()> & stop) override;

    void hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) override;

    void trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) override;

    void resolve(glm::uvec2 size, const kernel::film::Resolving & inputs) override;

    void count(glm::uvec2 size) override;

    std::optional<Counts> counts() const override;

 private:
    CpuDevice & device_;

    /** A tally for each pixel, row by row, while passes are counted. **/
    boost::shared_ptr<Buffer> tallies_;
    std::size_t counted_ { 0 };
};

};  // namespace v3d::moya::device
