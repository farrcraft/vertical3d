/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>

#include "Cage.h"

namespace v3d::editor::scene::item::lattice {

/**
 * A lattice: a box of control points, which the deformers of mesh items name and are bent by. The
 * box is centred on the item's origin with a size of 1, so the item's placement gives it its place
 * and its size. It shows in the views and is not rendered.
 **/
class Lattice final : public Item {
 public:
    static constexpr Kind KIND = Kind::Lattice;

    /**
     * A lattice with a Cage at rest.
     **/
    Lattice();

    Kind kind() const noexcept override;

    /**
     * The control points. The setter moves revision().
     **/
    const Cage& cage() const noexcept;
    void cage(const Cage& cage);

 private:
    Cage cage_;
};

};  // namespace v3d::editor::scene::item::lattice
