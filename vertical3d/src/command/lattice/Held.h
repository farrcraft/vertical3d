/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/manipulator/LatticePart.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>

#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The changes to a lattice's points, and to the meshes it bends.
 **/
namespace v3d::editor::command::lattice {

/**
 * A lattice whose points a gesture moves: what it held before, what it holds after, and where the
 * scene showed the points when the gesture began.
 **/
struct Held final {
    boost::shared_ptr<scene::item::lattice::Lattice> lattice{};
    std::vector<v3d::brep::Index> points{};     /**< the points the gesture moves **/
    scene::item::lattice::Cage shown{};
    scene::item::lattice::Cage before{};
    scene::item::lattice::Cage after{};

    /**
     * The start of a gesture on the points of a part.
     **/
    static Held of(const manipulator::LatticePart& part);

    /**
     * End the gesture, and give the lattice what it holds after. A number the gesture left where
     * the scene showed it is given back what the lattice held, so that rounding alone neither moves
     * a point nor keys it. One it moved counts as moved even where it ends at what the lattice
     * held.
     *
     * @param part the part the gesture moved, which says where each point has got to
     * @return the change as auto key takes it, whose two ends differ in the numbers the gesture
     *         moved, or nothing when it moved none
     **/
    std::optional<Keyed::Change> finish(const manipulator::LatticePart& part);
};

};  // namespace v3d::editor::command::lattice
