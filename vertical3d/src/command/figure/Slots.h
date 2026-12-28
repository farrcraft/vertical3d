/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Joint.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>

#include "Change.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::figure {

/**
 * Add a slot that shows nothing, in front of the others.
 *
 * @param subject the figure, whose slot is not read
 * @param joint the joint it stands on, which has to be one of the figure's
 * @param name what it is called, or empty for the joint's name in its rig. A name another slot has
 *        takes a number, as Scene::unused() gives it
 **/
[[nodiscard]] Change::Made addSlot(const Change::Subject& subject, const boost::shared_ptr<scene::item::flat::Joint>& joint, const std::string& name);

/**
 * Take a slot out, with its regions, the meshes linked to them and what the skins hold of these.
 * The image files stay.
 **/
[[nodiscard]] Change::Made removeSlot(const Change::Subject& subject);

/**
 * Copy a slot and its regions, on the same joint, directly in front of it. The copies are in the
 * skins the originals are in.
 * @param name what the copy is called, made unique as addSlot() makes it, or empty for the slot's
 **/
[[nodiscard]] Change::Made duplicateSlot(const Change::Subject& subject, const std::string& name);

/**
 * Take several slots out, or copy them, as removeSlot() and duplicateSlot() do one. The copies go
 * in front of the frontmost of them, in the same order, and each has its slot's name.
 *
 * @param subject the figure, whose slot is not read
 * @param slots the slots' ids, at least one of them the figure's. Any other is left out
 **/
[[nodiscard]] Change::Made removeSlots(const Change::Subject& subject, const std::set<std::int64_t>& slots);
[[nodiscard]] Change::Made duplicateSlots(const Change::Subject& subject, const std::set<std::int64_t>& slots);

/**
 * Give a slot a name, made unique as addSlot() makes it.
 **/
[[nodiscard]] Change::Made renameSlot(const Change::Subject& subject, const std::string& name);

/**
 * Put a slot on another joint of its figure.
 *
 * Keeping the place changes each region so that it stays where it is at the current frame. A
 * region holds no shear, so one that would need it keeps its x axis and its area. A mesh's points
 * move as well, and it stays bound as it was. It is refused for a joint scaled to nothing. It is
 * refused as well when a mesh that is not bound is linked to one of another slot, since the two
 * would no longer meet.
 **/
[[nodiscard]] Change::Made moveSlot(const Change::Subject& subject, const boost::shared_ptr<scene::item::flat::Joint>& joint, bool keepPlace);

/**
 * Move a slot in the setup draw order.
 * @param place its place once it has moved, 0 for the back
 **/
[[nodiscard]] Change::Made reorderSlot(const Change::Subject& subject, std::size_t place);

/**
 * Set a slot's colour, its dark colour or its blend mode.
 * @param dark the colour the darkest texel becomes, or nothing to tint by the slot's colour alone
 **/
[[nodiscard]] Change::Made colourSlot(const Change::Subject& subject, const glm::vec4& colour);
[[nodiscard]] Change::Made darkenSlot(const Change::Subject& subject, const std::optional<glm::vec3>& dark);
[[nodiscard]] Change::Made blendSlot(const Change::Subject& subject, scene::item::flat::Blend blend);

/**
 * Set what a slot shows at rest.
 * @param name the name of one of its attachments that a skin holds, or empty for nothing
 **/
[[nodiscard]] Change::Made showInSlot(const Change::Subject& subject, const std::string& name);

};  // namespace v3d::editor::command::figure
