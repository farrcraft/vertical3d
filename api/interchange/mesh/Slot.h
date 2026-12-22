/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::interchange::mesh {

/**
 * One of a mesh's material slots: its name, unique in the mesh, and the material that its faces
 * take, by its index in the scene, or none.
 **/
struct Slot {
    std::string name;
    std::optional<std::size_t> material;

    bool operator==(const Slot&) const = default;
};

/**
 * Add a slot to a mesh's, named after its material. A name that is taken gains _1, _2 and so on,
 * and an empty one is "material".
 *
 * @return the slot's index
 **/
std::size_t addSlot(std::vector<Slot>* slots, std::string_view name, std::optional<std::size_t> material);

};  // namespace v3d::interchange::mesh
