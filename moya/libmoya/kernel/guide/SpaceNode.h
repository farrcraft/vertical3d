/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <cstdint>

namespace v3d::moya::kernel::guide {

/**
 * A node of the tree over space. An inner node halves its box across axis, at the box's middle.
 * Its left child holds the lower half, and the node after it the upper. A leaf has no left child.
 * It holds the roots of its two quadtrees over directions. Kernel code draws directions from
 * sampling, which is kNoNode while the leaf has learned no light. Training samples add to
 * training.
 **/
struct SpaceNode {
    std::uint32_t left { kNoNode };
    std::uint32_t axis { 0 };
    std::uint32_t sampling { kNoNode };
    std::uint32_t training { kNoNode };

    MOYA_KERNEL bool leaf() const {
        return left == kNoNode;
    }
};

};  // namespace v3d::moya::kernel::guide
