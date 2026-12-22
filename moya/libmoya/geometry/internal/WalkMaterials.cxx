/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/internal/Walk.h>

#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/internal/Displaced.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::geometry::internal {

std::uint32_t Walk::material(const scene::Handle & handle) {
    const auto found = materialIndex_.find(handle.index);
    if (found != materialIndex_.end()) {
        return found->second;
    }
    kernel::surface::Material out;
    std::string space;
    const std::optional<scene::Handle> surface = scene_.target(handle, "surface");
    // a displacement that displaces nothing says why wherever its material is used
    const material::Compiled * displacement = programs_.displacement(handle.index);
    if (displacement != nullptr && displacement->values.empty()) {
        for (const std::string & message : displacement->reports) {
            report(message);
        }
    }
    if (programs_.compiles(handle.index)) {
        std::vector<std::string> said;
        out = programs_.place(handle.index, prototypes_, said);
        for (const std::string & message : said) {
            report(message);
        }
    }
    // a surface that is not compiled is diffuse, and so is an OSL surface where no OSL runs, each
    // of the surface node's colour
    const bool osl = surface && scene_.value(*surface, "language").stringArray().front() == "osl";
    if (surface && (!programs_.compiles(handle.index) || osl)) {
        for (const scene::Declaration & declaration : scene_.primvars(*surface)) {
            if (declaration.name != "Cs" || scene::floatsOf(declaration.type) != 3U) {
                continue;
            }
            const scene::Value & value = scene_.value(*surface, "Cs");
            const std::vector<float> & floats = value.floatArray();
            if (floats.size() >= 3U) {
                out.colour = glm::vec3 { floats[0], floats[1], floats[2] };
                out.coloured = 1;
                space = value.space();
            }
        }
    }
    const auto index = static_cast<std::uint32_t>(prototypes_.materials.size());
    prototypes_.materials.push_back(out);
    prototypes_.materialSpaces.push_back(space);
    prototypes_.materialHandles.push_back(handle);
    materialIndex_.emplace(handle.index, index);
    materialHandles_.push_back(handle);
    return index;
}

std::vector<std::uint32_t> Walk::materials(const scene::Handle & handle) {
    std::vector<std::uint32_t> out;
    bool named = false;
    for (const scene::Handle & each : scene_.value(handle, "material").handleArray()) {
        const bool held = each.valid() && scene_.contains(each);
        out.push_back(held ? material(each) : kernel::surface::kNoMaterial);
        named = named || held;
    }
    return named ? out : std::vector<std::uint32_t> {};
}

std::vector<std::uint32_t> Walk::faceSlots(const scene::Handle & handle) {
    const std::vector<std::int32_t> & slots = scene_.value(handle, "slot").integerArray();
    std::vector<std::uint32_t> out;
    if (std::ranges::count(slots, 0) == std::ranges::ssize(slots)) {
        return out;
    }
    if (slots.size() != scene_.value(handle, "vertices").integerArray().size()) {
        report(scene_.schema().kind(handle.kind).name + " " + scene_.name(handle) + " has a slot for some of its faces but not all, and has every face in slot 0");
        return out;
    }
    out.reserve(slots.size());
    for (const std::int32_t slot : slots) {
        // a slot below zero wraps past the length of any list
        out.push_back(static_cast<std::uint32_t>(slot));
    }
    return out;
}

void Walk::placeSlots() {
    for (const char * kind : { "mesh", "subdivision" }) {
        for (const scene::Handle & handle : scene_.objects(kind)) {
            const auto found = geometryIndex_.find(handle.index);
            if (found == geometryIndex_.end()) {
                continue;
            }
            const std::vector<std::uint32_t> slots = faceSlots(handle);
            if (slots.empty()) {
                continue;
            }
            Geometry & mesh = prototypes_.geometries[found->second];
            mesh.slots = static_cast<std::uint32_t>(prototypes_.slots.size());
            for (std::uint32_t triangle = 0; triangle < mesh.count; ++triangle) {
                prototypes_.slots.push_back(slots[prototypes_.faces[mesh.first + triangle]]);
            }
        }
    }
}

const material::Compiled * Walk::displacementOf(std::uint32_t material) {
    if (material >= materialHandles_.size()) {
        return nullptr;
    }
    const material::Compiled * out = programs_.displacement(materialHandles_[material].index);
    if (out == nullptr) {
        return nullptr;
    }
    for (const std::string & message : out->reports) {
        report(message);
    }
    return out->values.empty() ? nullptr : out;
}

Displaced Walk::displacedOf(const Uncut & uncut, const Placement & placement) {
    Displaced out;
    if (placement.naming >= prototypes_.instances.size()) {
        return out;
    }
    const Instance & naming = prototypes_.instances[placement.naming];
    // the place among the displacements of the one a slot's material gives
    std::map<std::uint32_t, std::uint32_t> bySlot;
    const auto placeOf = [&](std::uint32_t slot) {
        const auto found = bySlot.find(slot);
        if (found != bySlot.end()) {
            return found->second;
        }
        std::uint32_t place = Displaced::kNone;
        if (const material::Compiled * displacement = displacementOf(naming.materialOf(slot)); displacement != nullptr) {
            const auto held = std::ranges::find(out.each, displacement);
            place = static_cast<std::uint32_t>(held - out.each.begin());
            if (held == out.each.end()) {
                out.each.push_back(displacement);
            }
        }
        bySlot.emplace(slot, place);
        return place;
    };
    const std::vector<std::uint32_t> slots = faceSlots(uncut.handle);
    if (slots.empty()) {
        placeOf(0U);
        return out;
    }
    for (const std::uint32_t slot : slots) {
        out.faces.push_back(placeOf(slot));
    }
    if (!out.faces.empty() && std::ranges::count(out.faces, out.faces.front()) == std::ranges::ssize(out.faces)) {
        out.faces.clear();
    }
    return out;
}

};  // namespace v3d::moya::geometry::internal
