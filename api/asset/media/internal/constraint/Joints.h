/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace v3d::asset::media::internal::constraint {

/**
 * The joints a skeleton's or a rig's constraints can name, which the file gives by their nodes.
 **/
class Joints final {
 public:
    /**
     * @param data the file, which outlives this
     * @param nodes each joint's node, to its index in the skeleton or the rig
     * @param parents by joint: its parent's index, always lower than its own, or -1
     **/
    Joints(const cgltf_data& data, const std::map<const cgltf_node*, std::uint16_t>& nodes, const std::vector<std::int32_t>& parents);

    /**
     * @param node an index into the file's nodes
     * @return the joint the node is, or nothing for a node that is not one
     **/
    std::optional<std::uint16_t> at(std::int64_t node) const;

    /**
     * @return whether a joint is another one or stands below it, and so moves when that one does
     **/
    bool follows(std::uint16_t joint, std::uint16_t above) const;

 private:
    const cgltf_data& data_;
    std::map<const cgltf_node*, std::uint16_t> nodes_;
    std::vector<std::int32_t> parents_;
};

};  // namespace v3d::asset::media::internal::constraint
