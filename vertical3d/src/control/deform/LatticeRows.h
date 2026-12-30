/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>

#include "Parts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::deform {

/**
 * The rows of what a lattice has beside its placement.
 **/
class LatticeRows final {
 public:
    explicit LatticeRows(const Parts& parts);

    /**
     * Draw how many points a lattice has along each axis and how it blends between them, then the
     * offset of the selected point. With several selected it says how many. The counts cannot be
     * changed while a point has keys, and a line says so.
     *
     * @param numbers draws the numbers of the offset
     **/
    void draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const Numbers& numbers) const;

 private:
    void counts(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice) const;
    void interpolation(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice) const;
    void points(v3d::ui::Immediate* ui, const scene::item::lattice::Lattice& lattice, const Numbers& numbers) const;

    Parts parts_;
};

};  // namespace v3d::editor::control::deform
