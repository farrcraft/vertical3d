/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <optional>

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

/**
 * What an item holds of where it stands: its placement, and the rest a bone's is measured from.
 **/
struct Stand final {
    v3d::type::Transform placement;
    std::optional<v3d::type::Transform> rest{};     /**< nothing for an item that is not a bone **/
};

/**
 * @return where an item stands now
 **/
Stand standOf(const scene::item::Item& item);

/**
 * What puts an item somewhere in the space of its parent, or of the one it is about to be given.
 *
 * A bone takes a rest and keeps its placement, so its pose and its keys go on being measured from
 * where it now rests. Any other item takes a placement.
 *
 * @param pose the item's pose as the scene shows it
 * @param stands where the item is to stand
 **/
Stand moved(const scene::item::Item& item, const scene::Pose& pose, const v3d::type::Transform& stands);

/**
 * Give an item the placement, and a bone the rest, that a Stand holds.
 **/
void stand(scene::item::Item* item, const Stand& stand);

};  // namespace v3d::editor::command
