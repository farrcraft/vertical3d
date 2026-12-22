/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/slot/CutOuts.h>

#include <moya/libmoya/geometry/Group.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/slot/Slots.h>
#include <moya/libmoya/kernel/surface/Material.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace v3d::moya::geometry::slot {

namespace {

/** The slots of an instance's list whose materials are cut out, in order. **/
std::vector<std::uint32_t> cutSlots(const Prototypes & prototypes, const Instance & instance) {
    std::vector<std::uint32_t> out;
    for (std::size_t slot = 0; slot < instance.materials.size(); ++slot) {
        const std::uint32_t material = instance.materials[slot];
        if (material < prototypes.materials.size() && prototypes.materials[material].cutOut()) {
            out.push_back(static_cast<std::uint32_t>(slot));
        }
    }
    return out;
}

};  // namespace

CutOuts::CutOuts(const Prototypes & prototypes) : prototypes_(prototypes), byInstance_(prototypes.instances.size(), kNone) {
    std::map<std::vector<std::uint32_t>, std::uint32_t> numbered;
    for (std::size_t i = 0; i < prototypes.instances.size(); ++i) {
        std::vector<std::uint32_t> cut = cutSlots(prototypes, prototypes.instances[i]);
        if (cut.empty()) {
            continue;
        }
        const auto [found, added] = numbered.emplace(std::move(cut), static_cast<std::uint32_t>(lists_.size()));
        if (added) {
            lists_.push_back(found->first);
        }
        byInstance_[i] = found->second;
    }
    if (lists_.empty()) {
        return;
    }
    const Slots slots(prototypes);
    for (std::size_t i = 0; i < prototypes.geometries.size(); ++i) {
        slots_.push_back(slots.of(static_cast<std::uint32_t>(i)));
    }
}

bool CutOuts::listed(const Prototypes & prototypes, const Instance & instance) {
    return !cutSlots(prototypes, instance).empty();
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the instance, then the list around it
std::uint32_t CutOuts::within(std::uint32_t instance, std::uint32_t around) const {
    return prototypes_.instances[instance].materials.empty() ? around : byInstance_[instance];
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the geometry, then the list
bool CutOuts::reaches(std::uint32_t geometry, std::uint32_t list) const {
    if (list == kNone || geometry >= slots_.size()) {
        return false;
    }
    return std::ranges::any_of(lists_[list], [&](std::uint32_t slot) { return std::ranges::binary_search(slots_[geometry], slot); });
}

std::vector<bool> CutOuts::geometries() const {
    std::vector<bool> out(prototypes_.geometries.size(), false);
    // each group is visited once inside a chain of each list
    std::set<std::pair<std::uint32_t, std::uint32_t>> visited;
    std::vector<std::pair<const Group *, std::uint32_t>> pending { { &prototypes_.world, kNone } };
    while (!pending.empty()) {
        const auto [group, around] = pending.back();
        pending.pop_back();
        for (const std::uint32_t index : group->instances) {
            const Instance & instance = prototypes_.instances[index];
            const std::uint32_t list = within(index, around);
            if (instance.kind == Prototype::Geometry) {
                if (reaches(instance.prototype, list)) {
                    out[instance.prototype] = true;
                }
            } else if (instance.prototype < prototypes_.groups.size() && visited.insert({ instance.prototype, list }).second) {
                pending.emplace_back(&prototypes_.groups[instance.prototype], list);
            }
        }
    }
    return out;
}

};  // namespace v3d::moya::geometry::slot
