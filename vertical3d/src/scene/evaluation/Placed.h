/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/Properties.h>

#include <optional>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::evaluation {

/**
 * Where one item is, as an evaluation of its scene found it.
 *
 * The local matrix is measured in the parent's space, and the world matrix is the parent's
 * world matrix times the local one. An item with no parent has the identity as its parent's
 * world matrix.
 *
 * A 2D joint beneath a 2D joint scaled to nothing is the exception. What it does not inherit gives
 * it a world matrix that no local one gives, and its local matrix is its own placement.
 **/
struct Placed {
    /**
     * Where a 2D joint is in its figure, whose plane is z = 0 in the figure item's space. A 2D
     * joint in no figure lies in the space of the nearest item above it that is not a 2D joint.
     **/
    struct Flat final {
        glm::mat4 space{ 1.0F };    /**< the world matrix of the figure's space **/
        glm::mat3 joint{ 1.0F };    /**< the joint's matrix in the figure's space **/
    };

    glm::mat4 parent{ 1.0F };
    glm::mat4 local{ 1.0F };
    glm::mat4 world{ 1.0F };
    std::optional<Flat> flat{};     /**< nothing for an item that is not a 2D joint **/

    /**
     * Where constraints made the item stand in its parent's space, in place of where its own values
     * put it. Any shear the local matrix has is left out. It is nothing for an item that no
     * constraint poses, or only ones of no weight.
     **/
    std::optional<v3d::type::Transform> solved{};
};

/**
 * Where an item's own values put it, from its pose and where the item above it is. No constraint is
 * counted.
 * @param above where its parent is, or null for an item with none
 **/
Placed under(const Pose& pose, const Placed* above);

/**
 * The space a 2D joint placed beneath an item would lie in, and the matrix there of the 2D joint it
 * would be beneath.
 * @param above where the item is, or null for none
 * @return space is that of the item's figure when it is a 2D joint, and otherwise its own. joint is
 *         the identity when the item is not a 2D joint
 **/
Placed::Flat planeOf(const Placed* above);

};  // namespace v3d::editor::scene::evaluation
