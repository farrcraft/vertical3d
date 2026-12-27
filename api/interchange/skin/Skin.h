/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>

/**
 * The skins that move a scene's meshes with its nodes.
 **/
namespace v3d::interchange::skin {

/**
 * The joints that move the points of a mesh. A node names the skin its mesh wears, and the mesh's
 * influences name the skin's joints by their place in joints.
 *
 * A point stands, in the scene, at the sum over its influences of
 *
 *     share * joint's placement in the scene * joint's inverseBind * point
 *
 * where the shares are its weights divided by their sum. The placement of the node that holds the
 * mesh does not move such a point. A point with no influence stands where that node puts it, as a
 * point of a mesh with no skin does. The mesh's targets move a point before its joints do.
 *
 * That is the linear method. By dual quaternions, the turns and moves of the joints are averaged by
 * the same shares in place of the points each would give, which keeps the volume of a twist.
 **/
struct Skin {
    /**
     * How the motions of a point's joints are blended.
     **/
    enum class Method : std::uint8_t { Linear, DualQuaternion };

    /**
     * A node of the scene, by its index, and its matrix at the bind.
     *
     * inverseBind takes a point from the mesh's space to the joint's, as the two stood when the
     * mesh was bound. It belongs to the skin and not to the node, so two skins can bind one node at
     * two poses.
     **/
    struct Joint {
        std::size_t node = 0;
        glm::mat4 inverseBind { 1.0F };

        bool operator==(const Joint&) const = default;
    };

    std::string name {};
    std::vector<Joint> joints {};   /**< each node once **/
    Method method = Method::Linear;

    bool operator==(const Skin&) const = default;
};

/**
 * @param skin the skin the mesh would wear
 * @param mesh the mesh, with its influences
 * @param nodes how many nodes the scene has
 * @return whether a skin can move a mesh. It must have a joint, and each joint must be a node of
 *         the scene and be there once. The mesh must have a list of influences for each point,
 *         which names no joint the skin does not have
 **/
bool fits(const Skin& skin, const Mesh& mesh, std::size_t nodes);

};  // namespace v3d::interchange::skin
