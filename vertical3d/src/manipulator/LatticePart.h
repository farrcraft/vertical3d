/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>

#include <functional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::manipulator {

/**
 * The points one lattice contributes to a component target, by their numbers.
 *
 * A point moves on from where the evaluation shows it, which a curve may put elsewhere than the
 * lattice holds it. The offset that puts it where it goes is written into the lattice. The
 * lattice's other points are left as it holds them.
 **/
struct LatticePart final {
    boost::shared_ptr<scene::item::lattice::Lattice> lattice{};
    std::vector<v3d::brep::Index> points{};
    glm::mat4 world{ 1.0F };                /**< where the lattice is in the world **/
    scene::item::lattice::Cage shown{};     /**< its points as the evaluation showed them, and as each move has left them since **/

    /**
     * The selected points of a lattice, of which there may be none.
     **/
    static LatticePart selected(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::item::Components& components,
        const scene::evaluation::Evaluation& evaluation);

    /**
     * @return where each point is in the world
     **/
    std::vector<glm::vec3> positions() const;

    /**
     * Move the points, in one change of the lattice.
     * @param moved given the lattice's world matrix and a point in its own space, where the point
     *        goes, in its own space
     **/
    void reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved);
};

};  // namespace v3d::editor::manipulator
