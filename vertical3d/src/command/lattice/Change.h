/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::lattice {

/**
 * A change to a lattice or to what bends by one.
 **/
struct Change final {
    boost::shared_ptr<Command> command{};   /**< the change, not yet made, or empty when it changes nothing **/
    std::string said;                       /**< what the change did, in words, or that it changes nothing **/

    /**
     * Which deformer of which mesh item a change is to.
     **/
    struct Subject final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<scene::item::Mesh> mesh;
        std::string deformer{};     /**< empty for a new one **/
    };
};

/**
 * A change to make, or why there is none. Each function that makes one leaves the scene as it is.
 **/
using Made = std::expected<Change, v3d::type::Failure>;

/**
 * Put a new lattice round some mesh items as they show, and give each a deformer that bends by it,
 * after its others. The lattice becomes the selection.
 *
 * One mesh gives the lattice its own axes, and the lattice goes beneath the mesh's parent. Several
 * give it the world's axes and no parent. Along an axis the meshes have no size on, the box is a
 * tenth of its greatest size, so that it can still bend them.
 *
 * @param cage the new lattice's points
 **/
[[nodiscard]] Made fit(const boost::shared_ptr<scene::Scene>& scene, const scene::Meshes& meshes, const scene::item::lattice::Cage& cage);

/**
 * Have a deformer bend its mesh by a lattice. With no deformer named, the mesh is given a new one,
 * unless one of its deformers bends by the lattice already.
 **/
[[nodiscard]] Made use(const Change::Subject& subject, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice);

/**
 * Give a lattice other counts of points, which take up the shape it has, as Cage::resized() says. It
 * is refused while a point has keys, since the points are numbered again.
 **/
[[nodiscard]] Made resize(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice,
    const scene::item::lattice::Counts& counts);

/**
 * Set how the offsets of a lattice's points are blended between them.
 **/
[[nodiscard]] Made interpolate(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice,
    scene::item::lattice::Interpolation interpolation);

};  // namespace v3d::editor::command::lattice
