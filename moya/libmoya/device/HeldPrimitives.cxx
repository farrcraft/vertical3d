/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/HeldPrimitives.h>

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>
#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::device {

HeldPrimitives::HeldPrimitives(Device & device, const geometry::Prototypes & prototypes) {
    std::vector<kernel::geometry::Primitives::Held> geometries;
    geometries.reserve(prototypes.geometries.size());
    for (const geometry::Geometry & geometry : prototypes.geometries) {
        geometries.push_back(kernel::geometry::Primitives::Held { .form = geometry.form,
            .points = geometry.points,
            .widths = geometry.widths,
            .quadric = geometry.quadric,
            .controls = geometry.controls,
            .ends = geometry.ends });
    }
    points_ = uploaded(device, prototypes.points);
    widths_ = uploaded(device, prototypes.widths);
    quadrics_ = uploaded(device, prototypes.quadrics);
    controls_ = uploaded(device, prototypes.controls);
    ends_ = uploaded(device, prototypes.ends);
    times_ = uploaded(device, prototypes.times);
    geometries_ = uploaded(device, geometries);
    view_ = kernel::geometry::Primitives { .points = device::view<glm::vec3>(*points_),
        .widths = device::view<float>(*widths_),
        .quadrics = device::view<kernel::geometry::primitive::Quadric>(*quadrics_),
        .controls = device::view<glm::vec4>(*controls_),
        .ends = device::view<std::uint32_t>(*ends_),
        .times = device::view<float>(*times_),
        .geometries = device::view<kernel::geometry::Primitives::Held>(*geometries_) };
}

};  // namespace v3d::moya::device
