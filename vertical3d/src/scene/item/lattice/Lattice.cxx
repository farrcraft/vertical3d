/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lattice.h"

#include <vertical3d/src/scene/item/Item.h>

#include "Cage.h"

namespace v3d::editor::scene::item::lattice {

/**
 **/
Lattice::Lattice() {
}

/**
 **/
Item::Kind Lattice::kind() const noexcept {
    return KIND;
}

/**
 **/
const Cage& Lattice::cage() const noexcept {
    return cage_;
}

/**
 **/
void Lattice::cage(const Cage& cage) {
    cage_ = cage;
    changed();
}

};  // namespace v3d::editor::scene::item::lattice
