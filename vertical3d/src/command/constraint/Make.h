/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <string>

#include "Ready.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::constraint {

/**
 * What an artist asks for when one item is to follow another.
 *
 * A point is a constraint of the parent kind with no weight on the rotation and the scale.
 **/
enum class Follow : std::uint8_t { Ik, Aim, Parent, Point };

/**
 * The constraints to make, all following one item.
 **/
struct Wanted final {
    Follow follow = Follow::Parent;
    scene::Items items{};                           /**< what is posed. The joints of a chain can be in any order **/
    boost::shared_ptr<scene::item::Item> target{};  /**< what they follow **/
    bool snap = false;                              /**< whether the items go to the target, rather than stay where they are **/
    std::string name{};                             /**< what the constraint is called, or empty for its kind's title **/
};

/**
 * Work out the constraints that have items follow another from now on. An ik is one constraint
 * over all its joints. Each other kind is a constraint for each item, since each has an offset of
 * its own.
 *
 * Without snap, every item stays where the current frame shows it:
 *
 * - A parent and a point hold the item's place from the target as their offset.
 * - An aim points the direction that faces the target already.
 * - An ik holds no offset. When the end of its chain is not on the target, it follows a new group
 *   at that end, which goes beneath the target and is selected.
 *
 * With snap, an item takes the target's place, points its own axis at it, or puts its chain's end
 * on it. That axis is a joint's bone, and -z of any other item, which is the way a camera looks.
 *
 * @return the change, which is one for undo, or why there is none: an item or the target is
 *         missing, the scene refuses the constraint, or one of them is scaled to nothing
 **/
[[nodiscard]] std::expected<Ready, v3d::type::Failure> make(const boost::shared_ptr<scene::Scene>& scene, const Wanted& wanted);

};  // namespace v3d::editor::command::constraint
