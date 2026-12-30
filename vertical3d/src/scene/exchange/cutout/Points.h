/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Vertices.h>

#include <cstdint>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

/**
 * The cut-out rigs of an interchange scene as the editor's figures.
 **/
namespace v3d::editor::scene::exchange::cutout {

/**
 * The points of a rig's attachment where the editor holds them, which is the space of the joint
 * their slot stands on.
 **/
struct Points final {
    using Vertices = v3d::animation::rig::attachment::Vertices;
    using Shares = std::vector<Vertices::Influence>;

    std::vector<glm::vec2> positions;

    /**
     * The joints that move each point, each joint once in the order of the rig's and with a weight
     * above zero. It is empty for points that move with the slot's joint alone.
     **/
    std::vector<Shares> shares;
    std::vector<Vertices::Bind> binds;  /**< one for each joint the points are bound to, in the order of the rig's **/
    glm::mat3 standing{ 1.0F };         /**< from the space the file has the points in to that of the slot's joint **/

    /**
     * Take the points of an attachment.
     *
     * A bound point follows its joints as it did, so its binds are measured from its new space. A
     * joint the file gives no bind is bound as it stands in the setup pose.
     *
     * @param joint the slot's joint, an index into the rig's
     * @param setup from the space of each of the rig's joints to the rig's, in the setup pose
     **/
    static Points of(const Vertices& vertices, std::uint16_t joint, const std::vector<glm::mat3>& setup);

    /**
     * An offset of a point in the file, in the space of the slot's joint.
     **/
    glm::vec2 offset(const glm::vec2& read) const;
};

};  // namespace v3d::editor::scene::exchange::cutout
