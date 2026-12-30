/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include "Made.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 * How far along a bone a joint is put when no place is given.
 **/
inline constexpr float HALFWAY = 0.5F;

/**
 * Put a joint between a joint and the one it is directly beneath, on the line between them.
 *
 * It is turned as the upper one is, and its bone runs the same way, to the lower one. An upper bone
 * that ends at the lower joint is shortened to end at the new one. The lower joint stays where it
 * is at every frame, and nothing that follows either is changed.
 *
 * @param lower a joint of either kind, which gives the new one its kind
 * @param at how far along the line the new joint is, above 0 and below 1
 **/
[[nodiscard]] Made insert(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& lower, float at = HALFWAY);

/**
 * Take joints out, and keep what is beneath them.
 *
 * What is beneath a joint goes beneath its parent and stays where it is. What followed the joint
 * follows the nearest joint of its kind above it, from where both stand now, so a mesh keeps its
 * shape at this frame. With no joint above it, a weight group follows none and a slot goes.
 **/
[[nodiscard]] Made remove(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items);

/**
 * A joint, the one it is to go beneath, and whether it goes to the end of that one's bone.
 **/
struct Link final {
    boost::shared_ptr<scene::item::Item> joint;
    boost::shared_ptr<scene::item::Item> to;
    bool tip = false;
};

/**
 * Put a joint beneath another joint of its kind. It stays where it is, or moves to the end of the
 * other's bone with everything beneath it. Whatever follows a joint that moves stays as it is.
 **/
[[nodiscard]] Made connect(const boost::shared_ptr<scene::Scene>& scene, const Link& link);

};  // namespace v3d::editor::command::chain
