/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * Where a grown frame lies on the one before it, which reaches from 0 to 1 with y running up.
 **/
struct Reach final {
    glm::vec2 corner{ 0.0F };   /**< its lower left corner **/
    glm::vec2 size{ 1.0F };

    bool operator==(const Reach& other) const = default;
};

};  // namespace v3d::editor::scene::exchange::painted::again
