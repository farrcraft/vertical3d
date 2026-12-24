/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace v3d::asset::media::internal::constraint {

Joints::Joints(const cgltf_data& data, const std::map<const cgltf_node*, std::uint16_t>& nodes, const std::vector<std::int32_t>& parents) :
    data_(data),
    nodes_(nodes),
    parents_(parents) {
}

std::optional<std::uint16_t> Joints::at(std::int64_t node) const {
    if (node < 0 || static_cast<std::uint64_t>(node) >= data_.nodes_count) {
        return std::nullopt;
    }
    const auto found = nodes_.find(&data_.nodes[node]);
    return found != nodes_.end() ? std::optional<std::uint16_t>(found->second) : std::nullopt;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the joint asked about, then the one above
bool Joints::follows(std::uint16_t joint, std::uint16_t above) const {
    std::int32_t at = joint;
    while (at > static_cast<std::int32_t>(above)) {
        at = parents_[static_cast<std::size_t>(at)];
    }
    return at == static_cast<std::int32_t>(above);
}

};  // namespace v3d::asset::media::internal::constraint
