/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/structures/Given.h>

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <span>
#include <stdexcept>

namespace v3d::moya::integrate::internal::structures {

Given::Given(device::CpuDevice & device, const geometry::Prototypes & given) : device_(device), prototypes_(given) {
}

void Given::update(const scene::Scene & /* scene */) {
    if (!assembly_) {
        assembly_.emplace(accel::assemble(device_, prototypes_));
    }
}

const geometry::Prototypes & Given::prototypes() const {
    return prototypes_;
}

const accel::Assembly & Given::assembly() const {
    if (!assembly_) {
        throw std::logic_error("a render session read its hierarchies before it built them");
    }
    return *assembly_;
}

std::span<const std::uint32_t> Given::rebuiltGeometries() const {
    return {};
}

bool Given::keepsSurfaces(bool /* onlyCameras */) const {
    return true;
}

void Given::into(Built & /* record */) const {
}

};  // namespace v3d::moya::integrate::internal::structures
