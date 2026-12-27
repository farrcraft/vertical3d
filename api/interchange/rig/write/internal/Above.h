/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include <glm/mat4x4.hpp>

namespace v3d::interchange::rig::write::internal {

/**
 * The joint above a joint's node, and the place of what stands between the two.
 **/
struct Above final {
    std::optional<std::size_t> node{};     /**< the parent of the joint's node **/
    std::optional<std::uint16_t> joint{};  /**< the nearest joint above it **/
    glm::mat4 between{ 1.0F };
};

};  // namespace v3d::interchange::rig::write::internal
