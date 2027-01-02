/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skeleton.h"

#include <api/animation/Skeleton.h>
#include <api/interchange/Node.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <vector>

namespace v3d::interchange::constraint {

std::optional<std::uint16_t> Skeleton::jointOf(std::size_t node) const {
    const auto found = std::ranges::lower_bound(nodes, node);
    return found != nodes.end() && *found == node ? std::optional(static_cast<std::uint16_t>(found - nodes.begin())) : std::nullopt;
}

std::optional<Skeleton> skeletonOf(const std::vector<Node>& nodes, const std::vector<std::size_t>& wanted) {
    std::set<std::size_t> held;
    for (const std::size_t node : wanted) {
        for (std::optional<std::size_t> at = node; at && held.insert(*at).second; at = above(nodes, *at)) {
        }
    }
    if (held.size() > std::numeric_limits<std::uint16_t>::max()) {
        return std::nullopt;
    }
    Skeleton made;
    made.nodes.assign(held.begin(), held.end());
    for (const std::size_t node : made.nodes) {
        v3d::animation::Skeleton::Joint joint;
        joint.name = nodes[node].name;
        // a parent's node comes before its child's, so its joint does too
        const std::optional<std::size_t> parent = above(nodes, node);
        joint.parent = parent ? static_cast<std::int32_t>(*made.jointOf(*parent)) : -1;
        joint.translation = nodes[node].placement.position;
        joint.rotation = nodes[node].placement.rotation;
        joint.scale = nodes[node].placement.scale;
        made.joints.joints.push_back(joint);
    }
    return made;
}

std::optional<std::size_t> above(const std::vector<Node>& nodes, std::size_t node) {
    const std::optional<std::size_t>& parent = nodes[node].parent;
    return parent && *parent < node ? parent : std::nullopt;
}

};  // namespace v3d::interchange::constraint
