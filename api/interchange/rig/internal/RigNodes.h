/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/interchange/rig/constraint/RigConstraints.h>

#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::rig::internal {

/**
 * Where a rig's parts are in the file, for the clips to find what a channel keys.
 **/
struct RigNodes final {
    std::map<const cgltf_node*, std::uint16_t> joints;       /**< a joint's node to its index in the rig **/
    std::map<const cgltf_node*, std::uint32_t> attachments;  /**< an attachment's node to its index in the rig **/

    /**
     * By joint: whether its node is a child of its parent joint's, or of the rig's space, so that
     * the node's own keys are the joint's.
     **/
    std::vector<bool> keyed;
    std::vector<float> angles;          /**< by joint: its setup rotation, which its first key is unwrapped toward **/
    std::vector<std::uint16_t> slotOf;  /**< by attachment: the slot it is on **/
    std::vector<std::int32_t> nameOf;   /**< by attachment: the index into its slot's names **/
    std::vector<std::int64_t> orders;   /**< by slot: its order at rest, which a draw order key changes **/

    /**
     * By attachment: the V3D_rig sequence of its node at rest, or an empty object for one with
     * none.
     **/
    std::vector<boost::json::object> sequences;
    std::vector<const cgltf_image*> images;  /**< by image of the rig: the file's own, or null when it has none **/

    /**
     * The channels that key a part of the rig, those it leaves out among them.
     **/
    std::set<const cgltf_animation_channel*> channels;
    constraint::RigConstraints::Found constraints;  /**< what can be keyed of each constraint, and the sliders to give clips **/
};

};  // namespace v3d::interchange::rig::internal
