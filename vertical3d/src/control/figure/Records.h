/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <cstdint>
#include <vector>

#include "Record.h"

namespace v3d::editor::control::figure {

/**
 * A slot of the setup.
 **/
Record slotRecord(const scene::item::flat::Setup& setup, const scene::item::flat::Slot& slot);

/**
 * The slots that stand on a joint, the front of the draw order first.
 *
 * @param joint the joint's document id
 **/
std::vector<Record> slotsOf(const scene::item::flat::Setup& setup, std::int64_t joint);

/**
 * What a slot can show while the figure wears the skin it does, in the order the figure holds it.
 * That is what the skin gives the slot, and what the default skin gives under any other name.
 **/
std::vector<Record> attachmentsOf(const scene::item::flat::Setup& setup, const scene::item::flat::Slot& slot);

/**
 * The figure's skins in their order, the default one first.
 **/
std::vector<Record> skinsOf(const scene::item::flat::Setup& setup);

/**
 * The row the skins are under.
 **/
Record skinsHeading();

};  // namespace v3d::editor::control::figure
