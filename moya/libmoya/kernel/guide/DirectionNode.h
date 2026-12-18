/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::moya::kernel::guide {

/**
 * A node of a quadtree that directions are drawn from. Its quadrants are its square's quarters:
 * the first two along x at the lower y, then the two at the upper. A quadrant's child is the node
 * that divides it further, or kNoNode where the quadrant is a leaf. A quadrant's chance is its
 * share of the light the node's square learned.
 **/
struct DirectionNode {
    glm::uvec4 children { kNoNode };
    glm::vec4 chances { 0.0F };
};

/**
 * The share of a node's light that one of its columns holds, column 0 at the lower x. Each
 * column's share is its two chances over all four, so the two shares sum to one to rounding.
 **/
MOYA_KERNEL inline float columnShare(const DirectionNode & node, std::uint32_t column) {
    const float lower = node.chances[0] + node.chances[2];
    const float upper = node.chances[1] + node.chances[3];
    const float sum = lower + upper;
    if (!(sum > 0.0F)) {
        return 0.5F;
    }
    return (column == 0U ? lower : upper) / sum;
}

/** The share of a column's light that one of its two quadrants holds, row 0 at the lower y. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the column, then the row
MOYA_KERNEL inline float rowShare(const DirectionNode & node, std::uint32_t column, std::uint32_t row) {
    const float lower = node.chances[static_cast<glm::vec4::length_type>(column)];
    const float upper = node.chances[static_cast<glm::vec4::length_type>(column + 2U)];
    const float sum = lower + upper;
    if (!(sum > 0.0F)) {
        return 0.5F;
    }
    return (row == 0U ? lower : upper) / sum;
}

};  // namespace v3d::moya::kernel::guide
