/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::animation::rig::attachment {

/**
 * Points that move with the rig's joints, as a skinned mesh's do. Each position is in the rig's
 * space with every joint in its setup pose. A point moves by each joint's change from its setup
 * pose, weighted.
 **/
struct Vertices final {
    /**
     * A joint and the share of a vertex it moves.
     **/
    struct Influence final {
        std::uint16_t joint{ 0 };
        float weight{ 1.0F };
    };

    std::vector<glm::vec2> positions;

    /**
     * One list of influences for each position, whose weights sum to one. Empty for points that
     * move with the slot's joint alone.
     **/
    std::vector<std::vector<Influence>> influences;
};

};  // namespace v3d::animation::rig::attachment
