/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/slot/Slots.h>

#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/slot/Worn.h>
#include <moya/libmoya/kernel/surface/Geometry.h>
#include <moya/libmoya/kernel/surface/Material.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace v3d::moya::geometry::slot {

Slots::Slots(const Prototypes & prototypes) : prototypes_(prototypes) {
    held_.reserve(prototypes.geometries.size());
    for (const Geometry & geometry : prototypes.geometries) {
        if (geometry.slots == kernel::surface::kNoSlots) {
            held_.push_back({ 0U });
            continue;
        }
        const auto first = prototypes.slots.begin() + static_cast<std::ptrdiff_t>(geometry.slots);
        const std::set<std::uint32_t> distinct(first, first + static_cast<std::ptrdiff_t>(geometry.count));
        held_.emplace_back(distinct.begin(), distinct.end());
    }
}

const std::vector<std::uint32_t> & Slots::of(std::uint32_t geometry) const {
    return held_[geometry];
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the geometry, then the instance
std::vector<Worn> Slots::worn(std::uint32_t geometry, std::uint32_t naming) const {
    std::vector<Worn> out;
    if (naming >= prototypes_.instances.size()) {
        return out;
    }
    const std::vector<std::uint32_t> & slots = held_[geometry];
    for (const std::uint32_t slot : slots) {
        const std::uint32_t material = prototypes_.instances[naming].materialOf(slot);
        if (material == kernel::surface::kNoMaterial) {
            continue;
        }
        const auto found = std::ranges::find(out, material, &Worn::material);
        if (found != out.end()) {
            found->slots.push_back(slot);
        } else {
            out.push_back(Worn { .material = material, .slots = { slot } });
        }
    }
    if (out.size() == 1U && out.front().slots.size() == slots.size()) {
        out.front().slots.clear();
    }
    return out;
}

std::vector<bool> Slots::taking(std::uint32_t geometry, const Worn & worn) const {
    std::vector<bool> out;
    const Geometry & held = prototypes_.geometries[geometry];
    if (worn.slots.empty() || held.slots == kernel::surface::kNoSlots) {
        return out;
    }
    out.reserve(held.count);
    for (std::uint32_t primitive = 0; primitive < held.count; ++primitive) {
        out.push_back(std::ranges::binary_search(worn.slots, prototypes_.slots[held.slots + primitive]));
    }
    return out;
}

};  // namespace v3d::moya::geometry::slot
