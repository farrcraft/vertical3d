/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <glm/ext/matrix_double4x4.hpp>

namespace v3d::interchange::usd::internal::skel {

/**
 * Nodes that skins name, with the nodes between them, which are written as one set of joints.
 * Each way the skins bind them is a skeleton of its own.
 **/
struct Rig {
    /**
     * One joint of a skeleton that is to be written.
     **/
    struct Bone {
        std::string path;                    /**< its name after those of the joints above it, as UsdSkel names a joint **/
        std::optional<std::size_t> above {}; /**< the joint above it, by its place in the rig **/
        /**
         * The node whose placement and keys it has. A joint with none stands where the joint above
         * it does, or the skeleton.
         **/
        std::optional<std::size_t> node {};
        /**
         * Whether it is there for the points of a mesh that follow no joint, and is no joint of the
         * scene.
         **/
        bool stand = false;
    };

    /**
     * Where a rig's joints stood when meshes were bound to them, in the space of the rig. A place
     * is empty until a skin gives it.
     **/
    struct Bind {
        std::string name;
        std::vector<std::optional<glm::dmat4>> places;
    };

    /**
     * How the mesh of a node follows a rig.
     **/
    struct Dress {
        std::size_t rig = 0;
        std::size_t bind = 0;
        /**
         * Where the mesh stood when it was bound, in the space of the rig.
         **/
        glm::dmat4 place { 1.0 };
        std::vector<std::size_t> bones {};      /**< the joints of its skin, in their order, by their places in the rig **/
        std::optional<std::size_t> stand {};    /**< the joint its points with no influence follow **/
        std::vector<std::string> targets {};    /**< a name for each of its mesh's targets, which no other target of the rig has **/
    };

    std::optional<std::size_t> parent {};   /**< the node the joints are beneath, or none at the top **/
    std::vector<Bone> bones {};             /**< each after the one above it **/
    std::vector<Bind> binds {};
    std::vector<std::size_t> wearers {};    /**< the nodes whose meshes follow the joints **/
};

};  // namespace v3d::interchange::usd::internal::skel
