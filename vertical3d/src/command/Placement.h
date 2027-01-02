/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <optional>

#include <glm/mat4x4.hpp>

namespace v3d::editor::command {

/**
 * Whether two placements are the same to within a tolerance.
 *
 * A manipulator writes one of translation, rotation and scale on an item. A gesture is undone
 * by restoring the item's whole placement, so the record does not depend on which manipulator
 * made it. A gesture that measured nothing still composes a rotation and adds a zero offset, so
 * the two ends of it differ in the last bits without the item having moved.
 **/
bool same(const v3d::type::Transform& first, const v3d::type::Transform& second);
bool same(const scene::item::flat::Placement& first, const scene::item::flat::Placement& second);

/**
 * What an item holds of where it stands: its placement, and the rest a joint's is measured from. A
 * 2D joint has both in flat, and its placement is not read.
 **/
struct Stand final {
    v3d::type::Transform placement;
    std::optional<v3d::type::Transform> rest{};     /**< nothing for an item that is not a joint **/
    std::optional<scene::item::flat::Pose> flat{};     /**< nothing for an item that is not a 2D joint **/
};

/**
 * @return where an item stands now
 **/
Stand standOf(const scene::item::Item& item);

/**
 * What puts an item somewhere in the space of its parent, or of the one it is about to be given.
 *
 * A joint takes a rest and keeps its placement, so its pose and its keys go on being measured from
 * where it now rests. Any other item takes a placement. movedUnder() is for a 2D joint too.
 *
 * @param pose the item's pose as the scene shows it
 * @param stands where the item is to stand
 **/
Stand moved(const scene::item::Item& item, const scene::Pose& pose, const v3d::type::Transform& stands);

/**
 * @return the world matrix an item has by its own values, beneath its parent where that is shown.
 *         A constraint that poses the item is not counted, so what is worked out from this changes
 *         the item's own values and not what the constraint makes of them
 * @param pose the item's pose as the scene shows it
 * @param placed where the item is shown
 **/
glm::mat4 heldAt(const scene::Pose& pose, const scene::evaluation::Placed& placed);

/**
 * What keeps an item where it is in the world beneath another item.
 *
 * A 2D joint takes a rest, and stays exactly where it was in the plane it moves to. What it has
 * off that plane is lost. It goes on inheriting what it did. Where its new parent, or the space of
 * its figure, is scaled to nothing, no rest keeps it in place, and it keeps the one it had. Any
 * other item takes what moved() gives, and loses any shear its world matrix has.
 *
 * @param pose the item's pose as the scene shows it
 * @param world the item's world matrix, as heldAt() gives it
 * @param above where its new parent is, or null for none
 **/
Stand movedUnder(const scene::item::Item& item, const scene::Pose& pose, const glm::mat4& world, const scene::evaluation::Placed* above);

/**
 * Give an item the placement, and a joint the rest, that a Stand holds.
 **/
void stand(scene::item::Item* item, const Stand& stand);

};  // namespace v3d::editor::command
