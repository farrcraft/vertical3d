/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/guide/Square.h>

#include <cstdint>

namespace v3d::moya::guide::internal {

/**
 * A node of a refined tree still to be filled. at is its index. from is the node of the learned
 * tree at the same square, or kNoNode where that tree has a leaf there. even is the sum each
 * quadrant holds when from is kNoNode, and depth is the node's depth.
 **/
struct Pending {
    std::uint32_t at { 0 };
    std::uint32_t from { kernel::guide::kNoNode };
    std::uint64_t even { 0 };
    std::uint32_t depth { 1 };
};

};  // namespace v3d::moya::guide::internal
