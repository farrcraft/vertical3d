/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <set>
#include <string>

namespace v3d::editor::scene {

/**
 * Some of a figure's slots, in the draw order, with their attachments and what each skin holds of
 * them. Every skin is there, though it may hold nothing, and owns no joint. A linked mesh stays
 * where its source is not among them, and so does a weld. A clip stays where its end slot is not
 * among them. The setup may therefore not pass Setup::check() by itself.
 * @param taken whether to take a slot
 **/
item::flat::Setup slotsOf(const item::flat::Setup& setup, const std::function<bool(const item::flat::Slot& slot)>& taken);

/**
 * The slots that stand on some joints, as slotsOf() takes them, with what each skin owns of the
 * joints.
 * @param joints tells a joint by its document id
 **/
item::flat::Setup slotsOn(const item::flat::Setup& setup, const std::function<bool(std::int64_t joint)>& joints);

/**
 * The same slots and attachments under ids of their own, each geometry copied. The skins keep
 * their ids. A linked mesh whose source is not among them stays linked to it, and a clip whose end
 * slot is not ends there still.
 *
 * A mesh is welded to the copy of its source. One whose source is not among them stays welded to
 * it when it keeps its joints. When it is bound to other joints it loses the weld and keeps its
 * weights, since the source would give it those of the joints it has left.
 *
 * @param joints the joint a copy stands on, is bound to or is owned by a skin as, by the joint its
 *        original is. Any other joint stays as it is
 * @param next the next document id to give, which is moved past those given
 **/
item::flat::Setup renumbered(const item::flat::Setup& setup, const std::map<std::int64_t, std::int64_t>& joints, std::int64_t* next);

/**
 * Why the slots on some joints cannot leave their figure with them. An attachment would then be
 * bound to a joint of another figure, a linked mesh or a weld parted from its source, or a clip
 * from its end slot.
 *
 * @param moving the document id of each joint that leaves
 * @return the reason, which names the slot and the attachment, or nothing when they can
 **/
std::string parted(const item::flat::Setup& setup, const std::set<std::int64_t>& moving);

/**
 * Put slots into a figure's setup, with their attachments. A slot whose name another has there
 * takes a number, as Scene::unused() gives it. What a skin holds and owns goes to the skin of the
 * same id, and what the default skin does goes to the default skin.
 *
 * @param into the setup, which is unchanged by a refusal
 * @param slots what slotsOf(), slotsOn() or renumbered() gave
 * @param place where in the draw order the first of them goes, 0 for the back
 * @return nothing, or a failure that names a skin that the setup does not have, and that holds one
 *         of the attachments or owns a joint
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> join(item::flat::Setup* into, const item::flat::Setup& slots, std::size_t place);

/**
 * An attachment of a slot, by its name. Of several of one name, it is the one that the skin the
 * figure shows holds, and then the one of the earliest skin.
 *
 * @param slot the slot's id
 * @param skin the id of the only skin to look in, or 0 for all of them and what none of them holds
 * @return the attachment, or null when there is none of the name. A change to the setup ends the
 *         pointer
 **/
item::flat::Attachment* attachmentNamed(item::flat::Setup* setup, std::int64_t slot, const std::string& name, std::int64_t skin = 0);

/**
 * Whether some skin gives a slot an attachment of a name, as it has to for the slot to show it.
 **/
bool gives(const item::flat::Setup& setup, std::int64_t slot, const std::string& name);

};  // namespace v3d::editor::scene
