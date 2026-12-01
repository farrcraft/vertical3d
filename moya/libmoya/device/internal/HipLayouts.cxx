/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/internal/HipLayouts.h>

#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/accel/Sweep.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Slot.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/device/internal/HipLayout.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Group.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Motion.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Sampled.h>
#include <moya/libmoya/kernel/surface/Material.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::device::internal {

HipLayout HipLayouts::layout(const geometry::Prototypes & prototypes, const glm::vec3 * points) {
    HipLayouts layouts(prototypes, points);
    layouts.reach(kWorld, kernel::geometry::kInstanceDepth, false);
    layouts.out_.placed = layouts.scene(kWorld, kernel::geometry::kInstanceDepth) != kNothing;
    return std::move(layouts.out_);
}

HipLayouts::HipLayouts(const geometry::Prototypes & prototypes, const glm::vec3 * points) : prototypes_(prototypes), points_(points) {
}

hip::HierarchiesInput::Frame HipLayouts::frameOf(const kernel::geometry::Key & key) {
    hip::HierarchiesInput::Frame out;
    const glm::vec3 axis { key.rotation.x, key.rotation.y, key.rotation.z };
    const float length = glm::length(axis);
    if (length > 0.0F) {
        const glm::vec3 unit = axis / length;
        out.axis[0] = unit.x;
        out.axis[1] = unit.y;
        out.axis[2] = unit.z;
        out.angle = 2.0F * std::atan2(length, key.rotation.w);
    }
    // glm's matrices are indexed by column, then row
    out.scale[0] = key.scale[0][0];
    out.scale[1] = key.scale[1][1];
    out.scale[2] = key.scale[2][2];
    out.shear[0] = key.scale[1][0];
    out.shear[1] = key.scale[2][0];
    out.shear[2] = key.scale[2][1];
    out.translation[0] = key.translation.x;
    out.translation[1] = key.translation.y;
    out.translation[2] = key.translation.z;
    out.time = key.time;
    return out;
}

hip::HierarchiesInput::Box HipLayouts::boxOf(const accel::Box & box) {
    hip::HierarchiesInput::Box out;
    out.lower[0] = box.lower.x;
    out.lower[1] = box.lower.y;
    out.lower[2] = box.lower.z;
    out.upper[0] = box.upper.x;
    out.upper[1] = box.upper.y;
    out.upper[2] = box.upper.z;
    return out;
}

const geometry::Group & HipLayouts::group(std::uint32_t index) const {
    return index == kWorld ? prototypes_.world : prototypes_.groups[index];
}

bool HipLayouts::left(const geometry::Instance & instance) {
    return instance.kind == geometry::Prototype::Volume || instance.visibility == 0U;
}

bool HipLayouts::cutOut(const geometry::Instance & instance, bool around) const {
    return instance.material == kernel::surface::kNoMaterial ? around : prototypes_.materials[instance.material].cutOut();
}

void HipLayouts::reach(std::uint32_t from, std::uint32_t room, bool around) {
    if (!reached_.insert(std::make_tuple(from, room, around)).second) {
        return;
    }
    for (const std::uint32_t index : group(from).instances) {
        const geometry::Instance & instance = prototypes_.instances[index];
        if (left(instance)) {
            continue;
        }
        const bool cut = cutOut(instance, around);
        if (instance.kind == geometry::Prototype::Geometry) {
            if (cut) {
                filtered_.insert(instance.prototype);
            }
        } else if (room > 1U) {
            reach(instance.prototype, room - 1U, cut);
        }
    }
}

std::uint32_t HipLayouts::geometryOf(std::uint32_t index) {
    if (const auto found = geometries_.find(index); found != geometries_.end()) {
        return found->second;
    }
    const geometry::Geometry & held = prototypes_.geometries[index];
    std::uint32_t out = kNothing;
    if (held.count > 0U) {
        out = static_cast<std::uint32_t>(out_.input.geometries.size());
        out_.input.geometries.push_back(inputOf(index, held));
    }
    geometries_.emplace(index, out);
    return out;
}

hip::HierarchiesInput::Geometry HipLayouts::inputOf(std::uint32_t index, const geometry::Geometry & held) const {
    hip::HierarchiesInput::Geometry out;
    if (held.form == kernel::geometry::primitive::Form::Triangles && !held.moves()) {
        out.type = filtered_.contains(index) ? hip::kFiltered : hip::kSolid;
        out.points = points_ + held.points.first;
        out.triangles = held.count;
        return out;
    }
    out.type = hip::kCustom;
    const kernel::geometry::Primitives::Held layout { .form = held.form,
        .points = held.points,
        .widths = held.widths,
        .quadric = held.quadric,
        .controls = held.controls,
        .ends = held.ends };
    const kernel::geometry::Sampled times = hip::timesOf(layout);
    const std::uint32_t segments = hip::segmentsOf(layout);
    const accel::Sweep sweep = accel::sweepOf(prototypes_, held);
    out.boxes.reserve(static_cast<std::size_t>(held.count) * segments);
    for (std::uint32_t primitive = 0; primitive < held.count; ++primitive) {
        for (std::uint32_t segment = 0; segment < segments; ++segment) {
            float begin = prototypes_.open;
            float end = prototypes_.close;
            if (segments > 1U) {
                const float from = prototypes_.times[times.times + segment];
                const float to = prototypes_.times[times.times + segment + 1U];
                begin = segment == 0U ? std::min(begin, from) : from;
                end = segment + 1U == segments ? std::max(end, to) : to;
            }
            out.boxes.push_back(boxOf(sweep(primitive, begin, end).swept()));
        }
    }
    return out;
}

std::uint32_t HipLayouts::scene(std::uint32_t from, std::uint32_t room) {
    if (const auto found = scenes_.find(std::make_pair(from, room)); found != scenes_.end()) {
        return found->second;
    }
    hip::HierarchiesInput::Scene placing;
    std::vector<hip::Slot> slots;
    for (const std::uint32_t index : group(from).instances) {
        const geometry::Instance & instance = prototypes_.instances[index];
        if (left(instance)) {
            continue;
        }
        hip::HierarchiesInput::Instance placed { .prototype = kNothing, .scene = false, .mask = instance.visibility, .frame = 0, .frames = 1 };
        hip::Slot slot { .id = instance.id, .scene = hip::kNoScene, .geometry = 0, .cut = hip::Cut::Inherited };
        if (instance.material != kernel::surface::kNoMaterial) {
            slot.cut = prototypes_.materials[instance.material].cutOut() ? hip::Cut::Out : hip::Cut::Solid;
        }
        if (instance.kind == geometry::Prototype::Geometry) {
            placed.prototype = geometryOf(instance.prototype);
            slot.geometry = instance.prototype;
        } else if (room > 1U) {
            placed.prototype = scene(instance.prototype, room - 1U);
            placed.scene = true;
            slot.scene = placed.prototype;
        }
        if (placed.prototype == kNothing) {
            continue;
        }
        placed.frame = static_cast<std::uint32_t>(out_.input.frames.size());
        if (instance.moves()) {
            for (const kernel::geometry::Key & key : instance.keys) {
                out_.input.frames.push_back(frameOf(key));
            }
            placed.frames = static_cast<std::uint32_t>(instance.keys.size());
        } else {
            out_.input.frames.push_back(frameOf(geometry::decompose(instance.transform, 0.0F)));
        }
        placing.instances.push_back(placed);
        slots.push_back(slot);
    }
    std::uint32_t out = kNothing;
    if (!placing.instances.empty()) {
        out = static_cast<std::uint32_t>(out_.input.scenes.size());
        out_.scenes.push_back(static_cast<std::uint32_t>(out_.slots.size()));
        out_.slots.insert(out_.slots.end(), slots.begin(), slots.end());
        out_.input.scenes.push_back(std::move(placing));
    }
    scenes_.emplace(std::make_pair(from, room), out);
    return out;
}

};  // namespace v3d::moya::device::internal
