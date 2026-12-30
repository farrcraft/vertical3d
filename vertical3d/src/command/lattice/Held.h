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
     * End the gesture, and take what the lattice holds as what it holds after. A number the gesture
     * left where the scene showed it is given back what the lattice held, so that rounding alone
     * neither moves a point nor keys it.
     *
     * @return whether the gesture moved a point
     **/
    bool finish();

    /**
     * @return the change as auto key takes it, which keys the numbers the gesture moved
     **/
    Keyed::Change keyed() const;
};

};  // namespace v3d::editor::command::lattice
