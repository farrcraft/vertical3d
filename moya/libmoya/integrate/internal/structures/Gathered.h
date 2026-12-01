/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/Assembler.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/internal/structures/Source.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <span>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::moya::colour {
class Config;
};  // namespace v3d::moya::colour

namespace v3d::moya::integrate::internal::structures {

/**
 * A source that gathers the scene's prototypes at each version through an assembler, on the
 * device and by the colour configuration, which outlive it.
 **/
class Gathered final : public Source {
 public:
    Gathered(device::CpuDevice & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger);

    void update(const scene::Scene & scene) override;
    const geometry::Prototypes & prototypes() const override;
    const accel::Assembly & assembly() const override;
    std::span<const std::uint32_t> rebuiltGeometries() const override;
    bool keepsSurfaces(bool onlyCameras) const override;
    void into(Built & record) const override;

 private:
    accel::Assembler assembler_;
};

};  // namespace v3d::moya::integrate::internal::structures
