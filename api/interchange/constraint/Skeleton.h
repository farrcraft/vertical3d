/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Skeleton.h>
#include <api/interchange/Node.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace v3d::interchange::constraint {

/**
 * Some nodes of a scene as the joints of a skeleton, for the engine's constraints to pose.
 **/
struct Skeleton final {
    v3d::animation::Skeleton joints{};  /**< in the scene's space, with no constraints **/
    std::vector<std::size_t> nodes{};   /**< the node of each joint, rising **/

    /**
     * @return the joint a node is, or nothing for a node that is none
     **/
    std::optional<std::uint16_t> jointOf(std::size_t node) const;
};

/**
 * @param nodes the scene's nodes
 * @param wanted the nodes that are joints. Every node above one is a joint too, so that each joint
 *        is placed from its own parent
 * @return the skeleton, or nothing when it has more joints than can be numbered
 **/
std::optional<Skeleton> skeletonOf(const std::vector<Node>& nodes, const std::vector<std::size_t>& wanted);

/**
 * @return the node another stands below, or nothing for one at the top. A parent comes before its
 *         children, and a node that says otherwise is at the top
 **/
std::optional<std::size_t> above(const std::vector<Node>& nodes, std::size_t node);

};  // namespace v3d::interchange::constraint
