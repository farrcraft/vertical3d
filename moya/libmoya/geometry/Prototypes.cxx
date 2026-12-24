/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/Prototypes.h>

#include <api/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/internal/Walk.h>
#include <moya/libmoya/scene/Scene.h>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::geometry {

Prototypes gather(device::CpuDevice & device, const v3d::colour::Config & config, const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger) {
    return internal::Walk(device, config, scene, logger, nullptr).take();
}

Prototypes gather(device::CpuDevice & device, const v3d::colour::Config & config, const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger,
    Cache & cache) {
    return internal::Walk(device, config, scene, logger, &cache).take();
}

Prototypes gather(const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger) {
    device::CpuDevice device(1);
    const v3d::colour::Config config;
    return gather(device, config, scene, logger);
}

Prototypes gather(const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger, Cache & cache) {
    device::CpuDevice device(1);
    const v3d::colour::Config config;
    return gather(device, config, scene, logger, cache);
}

};  // namespace v3d::moya::geometry
