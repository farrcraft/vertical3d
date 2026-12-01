/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/internal/structures/Source.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <optional>
#include <span>

namespace v3d::moya::integrate::internal::structures {

/**
 * A source over prototypes given, which it copies. Their hierarchies are built at the first
 * update, and kept. The device outlives the source.
 **/
class Given final : public Source {
 public:
    Given(device::CpuDevice & device, const geometry::Prototypes & given);

    void update(const scene::Scene & scene) override;
    const geometry::Prototypes & prototypes() const override;

    /** @throws std::logic_error before the first update **/
    const accel::Assembly & assembly() const override;

    /** Nothing: the prototypes never change. **/
    std::span<const std::uint32_t> rebuiltGeometries() const override;

    bool keepsSurfaces(bool onlyCameras) const override;
    void into(Built & record) const override;

 private:
    device::CpuDevice & device_;
    geometry::Prototypes prototypes_;
    std::optional<accel::Assembly> assembly_;
};

};  // namespace v3d::moya::integrate::internal::structures
