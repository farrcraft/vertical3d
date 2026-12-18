/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/guide/Quadtree.h>

#include <moya/libmoya/guide/internal/Pending.h>
#include <moya/libmoya/kernel/guide/DirectionNode.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include <glm/vec4.hpp>

namespace v3d::moya::guide {

namespace {

using kernel::guide::kNoNode;

/** The share of a node's light each of its quadrants holds when the light is even. **/
constexpr double kQuarter = 0.25;

/** The share of the light a quadrant at a depth holds when the light is even. **/
double evenShare(std::uint32_t depth) {
    double share = 1.0;
    for (std::uint32_t i = 0; i < depth; ++i) {
        share *= kQuarter;
    }
    return share;
}

/** A node index past the nodes appended before it, or kNoNode for none. **/
std::uint32_t shifted(std::uint32_t child, std::size_t first) {
    return child == kNoNode ? kNoNode : static_cast<std::uint32_t>(first + child);
}

};  // namespace

std::uint64_t total(const Quadtree & tree) {
    if (tree.empty()) {
        return 0U;
    }
    const QuadNode & root = tree.front();
    return root.sums[0] + root.sums[1] + root.sums[2] + root.sums[3];
}

Quadtree learned(const Quadtree & training, std::span<const std::uint64_t> sums) {
    if (sums.size() != 4U * training.size()) {
        throw std::invalid_argument("a training quadtree's sums are four to each of its nodes");
    }
    Quadtree out = training;
    for (std::size_t i = 0; i < out.size(); ++i) {
        for (std::size_t quadrant = 0; quadrant < 4U; ++quadrant) {
            out[i].sums[quadrant] = out[i].children[quadrant] == kNoNode ? sums[(4U * i) + quadrant] : 0U;
        }
    }
    // each node comes after its parent, so a child's sums are whole before its parent reads them
    for (std::size_t i = out.size(); i-- > 0;) {
        for (std::size_t quadrant = 0; quadrant < 4U; ++quadrant) {
            const std::uint32_t child = out[i].children[quadrant];
            if (child != kNoNode) {
                const QuadNode & below = out[child];
                out[i].sums[quadrant] = below.sums[0] + below.sums[1] + below.sums[2] + below.sums[3];
            }
        }
    }
    return out;
}

Quadtree refined(const Quadtree & learnt) {
    const std::uint64_t whole = total(learnt);
    Quadtree out(1);
    std::vector<internal::Pending> pending { internal::Pending { .from = learnt.empty() ? kNoNode : 0U } };
    while (!pending.empty()) {
        const internal::Pending next = pending.back();
        pending.pop_back();
        for (std::size_t quadrant = 0; quadrant < 4U; ++quadrant) {
            const std::uint64_t sum = next.from == kNoNode ? next.even : learnt[next.from].sums[quadrant];
            const double share = whole > 0U ? static_cast<double>(sum) / static_cast<double>(whole) : evenShare(next.depth);
            if (next.depth >= kDeepest || !(share > kDivided)) {
                continue;
            }
            const auto child = static_cast<std::uint32_t>(out.size());
            out[next.at].children[quadrant] = child;
            out.emplace_back();
            pending.push_back(internal::Pending {
                .at = child,
                .from = next.from == kNoNode ? kNoNode : learnt[next.from].children[quadrant],
                .even = sum / 4U,
                .depth = next.depth + 1U,
            });
        }
    }
    return out;
}

void appendSampling(const Quadtree & learnt, std::vector<kernel::guide::DirectionNode> & nodes) {
    const std::size_t first = nodes.size();
    for (const QuadNode & node : learnt) {
        kernel::guide::DirectionNode out;
        const std::uint64_t sum = node.sums[0] + node.sums[1] + node.sums[2] + node.sums[3];
        for (std::size_t quadrant = 0; quadrant < 4U; ++quadrant) {
            const auto at = static_cast<glm::uvec4::length_type>(quadrant);
            out.children[at] = shifted(node.children[quadrant], first);
            out.chances[at] = sum > 0U ? static_cast<float>(static_cast<double>(node.sums[quadrant]) / static_cast<double>(sum)) : 0.0F;
        }
        nodes.push_back(out);
    }
}

void appendTraining(const Quadtree & training, std::vector<glm::uvec4> & nodes) {
    const std::size_t first = nodes.size();
    for (const QuadNode & node : training) {
        nodes.emplace_back(shifted(node.children[0], first), shifted(node.children[1], first), shifted(node.children[2], first),
            shifted(node.children[3], first));
    }
}

};  // namespace v3d::moya::guide
