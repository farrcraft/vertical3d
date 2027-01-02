/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>
#include <api/animation/constraint/Keys.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Node.h>

#include <cstddef>
#include <set>
#include <vector>

namespace v3d::interchange::constraint {

/**
 * The nodes whose keys a game's clip of a skeleton holds: the joints, and the nodes between two of
 * them. A node between is part of the joint below it. A joint with none above it also has the nodes
 * that are not above the first such joint.
 *
 * @param nodes the scene's nodes
 * @param joints the joints of a skin by their nodes, in the skin's order
 **/
std::set<std::size_t> moved(const std::vector<Node>& nodes, const std::vector<std::size_t>& joints);

/**
 * Keys of nodes as the engine has them, for a slider's clip.
 *
 * @param channels the keys, of which those of a translation, a rotation or a scale are taken
 * @param joints the node of each joint
 * @param kept the nodes whose keys are taken, each of them one of the joints
 **/
std::vector<v3d::animation::Channel> jointChannels(const std::vector<Channel>& channels, const std::vector<std::size_t>& joints,
    const std::set<std::size_t>& kept);

/**
 * The keys of a slider's clip as a scene has them, the reverse of jointChannels(). A channel of a
 * joint that is not listed, or without a value for each key, is left out.
 **/
std::vector<Channel> nodeChannels(const std::vector<v3d::animation::Channel>& channels, const std::vector<std::size_t>& joints);

/**
 * @return the time of a clip's last key. A game plays the clip until then
 **/
float lastKey(const std::vector<v3d::animation::Channel>& channels, const v3d::animation::constraint::Keys& keys);

};  // namespace v3d::interchange::constraint
