/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>
#include <api/animation/Pose.h>
// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <map>
#include <vector>

#include <glm/mat4x4.hpp>

#include "Dropped.h"

namespace v3d::asset::media::internal {

/**
 * A joint of a skin with the nodes between it and the joint above it, folded into one joint of the
 * engine's skeleton. That joint stands where the file has the skin's.
 **/
class Fold final {
 public:
    /**
     * The channels of one animation that move each node.
     **/
    using Moves = std::map<const cgltf_node*, std::vector<const cgltf_animation_channel*>>;

    /**
     * @param joint the joint's node
     * @param parent the node of the nearest joint above it, or null for a joint with none
     * @param root the node the skeleton's root is the place of, or null for the scene itself. It
     *        is read for a joint with no parent.
     **/
    Fold(const cgltf_node& joint, const cgltf_node* parent, const cgltf_node* root);

    /**
     * @return the nodes folded into the joint, the highest first, without the joint's own
     **/
    const std::vector<const cgltf_node*>& between() const noexcept;

    /**
     * The joint's place at rest, from the joint above it or from the skeleton's root.
     *
     * @param dropped told of a shear, which a joint cannot hold
     **/
    v3d::animation::Pose::Joint rest(Dropped* dropped) const;

    /**
     * What an animation's keys of the joint and of the nodes between make of the joint.
     *
     * Keys of the joint alone stay as they are, or are moved, turned and scaled where what is
     * between scales evenly. Any others are sampled into linear keys of the joint's translation,
     * rotation and scale.
     *
     * @param dropped told of a shear, which a joint cannot hold
     * @return the channels, which leave their joint at 0, or none for an animation that moves none
     *         of the nodes
     **/
    std::vector<v3d::animation::Channel> channels(const Moves& moves, Dropped* dropped) const;

 private:
    std::vector<v3d::animation::Channel> sampled(const Moves& moves, Dropped* dropped) const;

    const cgltf_node& joint_;
    std::vector<const cgltf_node*> between_;
    glm::dmat4 from_{ 1.0 };   /**< the place the highest node between is measured from **/
    glm::dmat4 above_{ 1.0 };  /**< the place at rest of the joint's own parent node **/
    bool plain_{ true };       /**< whether the joint's own node is all there is **/
};

};  // namespace v3d::asset::media::internal
