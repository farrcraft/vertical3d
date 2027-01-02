/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <map>

#include "List.h"

namespace v3d::editor::scene::constraint {

/**
 * The numbers that each item holds for the constraints that pose it first, with their ranges.
 *
 * @param list constraints that each pose an item and have every number of their kind
 * @return the numbers by the item's document id, with no entry for an item that holds none
 **/
std::map<std::int64_t, item::Item::Numbers> numbersOf(const List& list);

};  // namespace v3d::editor::scene::constraint
