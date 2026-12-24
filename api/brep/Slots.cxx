/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slots.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Assign.h"
#include "Attributes.h"
#include "BRep.h"
#include "Index.h"
#include "Layer.h"

namespace v3d::brep {

namespace {

/**
 * Why a change that would renumber the faces is refused when their numbers cannot be read.
 **/
const char* const MISFIT = "the mesh's material attribute is of another domain or type";

/**
 * @return whether the mesh has a MATERIAL attribute that does not hold the faces' slots
 **/
bool misfits(const BRep& mesh) {
    const Layer* layer = mesh.attributes().find(Attributes::MATERIAL);
    return layer != nullptr && (layer->domain != Domain::Face || layer->type != Type::Int);
}

/**
 * Whether a slot can take a name, which is one no other slot has.
 *
 * @param own the place of the slot the name is for, whose own name does not count as taken
 **/
std::expected<void, v3d::type::Failure> nameable(const BRep& mesh, const std::string& name, std::size_t own) {
    if (name.empty()) {
        return v3d::type::fail("a material slot needs a name");
    }
    const std::vector<std::string>& slots = mesh.slots();
    const auto found = std::ranges::find(slots, name);
    if (found != slots.end() && static_cast<std::size_t>(found - slots.begin()) != own) {
        return v3d::type::fail("the mesh already has a material slot " + name);
    }
    return {};
}

};  // namespace

/**
 **/
std::optional<Index> slotOf(const BRep& mesh, Index face) {
    const std::vector<std::int32_t>* numbers = misfits(mesh) ? nullptr : mesh.attributes().values<std::int32_t>(Attributes::MATERIAL);
    if (numbers == nullptr || face >= numbers->size()) {
        return std::nullopt;
    }
    const std::int32_t number = (*numbers)[face];
    if (number < 0 || static_cast<std::size_t>(number) >= mesh.slots().size()) {
        return std::nullopt;
    }
    return static_cast<Index>(number);
}

/**
 **/
std::expected<Index, v3d::type::Failure> addSlot(BRep& mesh, const std::string& name) {
    const std::size_t place = mesh.slots().size();
    if (auto free = nameable(mesh, name, place); !free) {
        return std::unexpected(free.error());
    }
    if (misfits(mesh)) {
        return v3d::type::fail(MISFIT);
    }
    if (std::vector<std::int32_t>* numbers = mesh.attributes().values<std::int32_t>(Attributes::MATERIAL)) {
        for (std::int32_t& number : *numbers) {
            if (number < 0 || static_cast<std::size_t>(number) >= place) {
                number = NO_SLOT;
            }
        }
    }
    mesh.slots().push_back(name);
    mesh.touch();
    return static_cast<Index>(place);
}

/**
 **/
std::expected<void, v3d::type::Failure> renameSlot(BRep& mesh, Index slot, const std::string& name) {
    if (slot >= mesh.slots().size()) {
        return v3d::type::fail("the mesh has no material slot " + std::to_string(slot));
    }
    if (auto free = nameable(mesh, name, slot); !free) {
        return free;
    }
    if (mesh.slots()[slot] != name) {
        mesh.slots()[slot] = name;
        mesh.touch();
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> removeSlot(BRep& mesh, Index slot) {
    if (slot >= mesh.slots().size()) {
        return v3d::type::fail("the mesh has no material slot " + std::to_string(slot));
    }
    if (misfits(mesh)) {
        return v3d::type::fail(MISFIT);
    }
    const auto gone = static_cast<std::int32_t>(slot);
    if (std::vector<std::int32_t>* numbers = mesh.attributes().values<std::int32_t>(Attributes::MATERIAL)) {
        for (std::int32_t& number : *numbers) {
            if (number == gone) {
                number = NO_SLOT;
            } else if (number > gone) {
                number--;
            }
        }
    }
    mesh.slots().erase(mesh.slots().begin() + gone);
    if (mesh.slots().empty()) {
        mesh.attributes().remove(Attributes::MATERIAL);
    }
    mesh.touch();
    return {};
}

};  // namespace v3d::brep
