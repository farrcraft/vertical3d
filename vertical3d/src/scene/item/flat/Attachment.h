/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "LinkedMesh.h"
#include "Mesh.h"
#include "Region.h"

namespace v3d::editor::scene::item::flat {

/**
 * One thing a slot can show. It belongs to that slot, and any number of the figure's skins can hold
 * it.
 *
 * A slot shows an attachment by its name, and the skin says which attachment has the name. Two of
 * one slot can therefore share a name, as long as no skin holds both.
 **/
struct Attachment final {
    /**
     * What it shows, of any kind there is.
     **/
    using Shape = std::variant<Region, Mesh, LinkedMesh>;

    std::int64_t id = 0;        /**< unique within the document, and never reused in it **/
    std::string name;
    std::int64_t slot = 0;      /**< the id of its slot **/
    Shape shape;

    bool operator==(const Attachment& other) const = default;

    /**
     * @return the id of each part of an image it shows, whatever kind it is
     **/
    const std::vector<std::int64_t>& images() const;
};

};  // namespace v3d::editor::scene::item::flat
