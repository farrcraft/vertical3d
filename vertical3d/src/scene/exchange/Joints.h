/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange {

/**
 * Put an item where a file places it. A joint takes the placement as its rest, so nothing poses it
 * there.
 *
 * A placement scaled to nothing on an axis is no rest. The joint then rests at a scale of 1 on that
 * axis, and its own scale takes it to nothing. One that is not finite leaves the rest at the
 * parent's origin, and is the joint's own placement.
 **/
void placeAt(item::Item* item, const v3d::type::Transform& placement);

/**
 * @return what an item's own numbers are measured from: a joint's rest, or a transform that changes
 *         nothing for any other item
 **/
v3d::type::Transform restOf(const item::Item& item);

/**
 * Give each joint among some items a length and an axis, which a file does not hold.
 *
 * The bone runs to where the first joint directly beneath it rests, along the axis nearest to it. A
 * joint with none beneath it that rests away from it has the length and the axis of the joint above
 * it, or a new joint's when there is none.
 *
 * @param items parents before what is beneath them
 * @param parents the place in items of each one's parent
 **/
void lengthen(const std::vector<boost::shared_ptr<item::Item>>& items, const std::vector<std::optional<std::size_t>>& parents);

};  // namespace v3d::editor::scene::exchange
