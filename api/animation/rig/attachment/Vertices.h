/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace v3d::animation::rig::attachment {

/**
 * Points that move with the rig's joints, as a skinned mesh's do. A weighted point moves by each
 * joint's change from its bind, weighted.
 *
 * Without binds, each position is in the rig's space with every joint in its setup pose, which is
 * then the bind. With them, the positions are in the space the binds are measured from.
 **/
struct Vertices final {
    /**
     * A joint and the share of a vertex it moves.
     **/
    struct Influence final {
        std::uint16_t joint{ 0 };
        float weight{ 1.0F };
    };

    /**
     * Where a joint stood when the points were bound to it.
     **/
    struct Bind final {
        std::uint16_t joint{ 0 };
        glm::mat3 matrix{ 1.0F };  /**< from the positions' space to the joint's own, as a glTF inverse bind matrix is **/
    };

    std::vector<glm::vec2> positions;

    /**
     * One list of influences for each position, whose weights sum to one. A point with none, or
     * whose weights are all 0, moves with the slot's joint. Empty when every point does.
     **/
    std::vector<std::vector<Influence>> influences;

    /**
     * One for each joint that weights a point, or empty for points bound at the setup pose. A
     * joint with none moves points as though they were bound to it at its setup pose. They are
     * not used when influences is empty.
     **/
    std::vector<Bind> binds;
};

};  // namespace v3d::animation::rig::attachment
