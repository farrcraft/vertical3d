/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/exchange/Skinned.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>

/**
 * A skeleton and what it bends, in the form the engine plays.
 **/
namespace v3d::editor::scene::game {

/**
 * Everything of the scene that an engine's skeleton is made from. Two equal ones make the same
 * skeleton.
 *
 * It leaves out how the joints are posed and keyed. Items that stand between two joints are folded
 * into the joint below them, where they are held to stand.
 **/
struct Source final {
    /**
     * A joint, or a mesh item that holds the points its skin does not move.
     **/
    struct Joint final {
        std::int64_t id = 0;            /**< its document id **/
        std::int64_t parent = 0;        /**< that of the nearest joint above it, or 0 for none **/
        std::string name;               /**< its item's **/
        v3d::type::Transform rest{};    /**< where it rests from its parent, or from root with none **/

        bool operator==(const Joint& other) const;
    };

    /**
     * A joint a skin follows, by its document id, and the matrix from the mesh item's own space to
     * the joint's at the bind.
     **/
    using Bind = exchange::Skinned::Joint;

    glm::mat4 root{ 1.0F };         /**< the world matrix of what is above the first joint **/
    std::vector<Joint> joints{};    /**< each after its parent **/
    std::vector<Bind> binds{};      /**< in the skin's order. A joint bound at two poses has two **/

    /**
     * Read the whole skeleton of each of some joints: the topmost joint above it, and every joint
     * beneath that. An id that is not a 3D joint's is left out.
     **/
    static Source of(const Scene& scene, const std::set<std::int64_t>& joints);

    /**
     * Read the skeletons a mesh item's skin follows, and its binds.
     *
     * The item itself is the last joint and the last bind when the skin leaves a point with no
     * joint. Such a point stays with the item, and an engine moves a point only by a joint.
     **/
    static Source of(const Scene& scene, const item::Mesh& mesh, const exchange::Skinned& skinned);

    bool operator==(const Source& other) const = default;
};

/**
 * A matrix as a translation, a turn and a scale, which are all an engine's joint has. A shear is
 * left out, and the turn is the nearest one to the matrix.
 **/
v3d::type::Transform folded(const glm::dmat4& matrix);

};  // namespace v3d::editor::scene::game
