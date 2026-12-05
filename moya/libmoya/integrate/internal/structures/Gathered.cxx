/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/structures/Gathered.h>

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <span>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::integrate::internal::structures {

Gathered::Gathered(device::CpuDevice & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger) :
    assembler_(device, config, logger) {
}

void Gathered::update(const scene::Scene & scene) {
    assembler_.update(scene);
}

const geometry::Prototypes & Gathered::prototypes() const {
    return assembler_.prototypes();
}

const accel::Assembly & Gathered::assembly() const {
    return assembler_.assembly();
}

std::span<const std::uint32_t> Gathered::rebuiltGeometries() const {
    return assembler_.builtGeometries();
}

bool Gathered::keepsSurfaces(bool onlyCameras) const {
    const bool gatheredNothing = assembler_.builtGeometries().empty() && assembler_.builtGroups().empty() && assembler_.compiledMaterials().empty();
    return gatheredNothing && onlyCameras;
}

void Gathered::into(Built & record) const {
    record.geometries = assembler_.builtGeometries().size();
    record.groups = assembler_.builtGroups().size();
    record.compiled = assembler_.compiledMaterials().size();
}

};  // namespace v3d::moya::integrate::internal::structures
