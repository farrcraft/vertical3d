/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

namespace v3d::moya::accel::internal {

/**
 * A binary hierarchy, or part of one, of still or of moving nodes: its root is its first node. A
 * leaf names a run of references, and any other node its two children.
 **/
template <typename Node>
struct BinaryOf {
    std::vector<Node> nodes;
    std::vector<std::uint32_t> references;

    /** Adds a part built apart, its indices moved past what this holds, and gives its root. **/
    std::uint32_t join(const BinaryOf & part) {
        const auto nodeOffset = static_cast<std::uint32_t>(nodes.size());
        const auto referenceOffset = static_cast<std::uint32_t>(references.size());
        for (Node node : part.nodes) {
            if (node.leaf) {
                node.first += referenceOffset;
            } else {
                node.left += nodeOffset;
                node.right += nodeOffset;
            }
            nodes.push_back(node);
        }
        references.insert(references.end(), part.references.begin(), part.references.end());
        return nodeOffset;
    }
};

};  // namespace v3d::moya::accel::internal
