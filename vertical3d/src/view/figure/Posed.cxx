/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Posed.h"

#include <api/animation/rig/Part.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::view::figure {

/**
 **/
boost::shared_ptr<scene::item::Item> Posed::jointOf(std::size_t slot) const {
    return joints[rig->rig.slots[slot].joint];
}

/**
 **/
boost::shared_ptr<scene::item::Item> Posed::jointOf(const v3d::animation::rig::Part& part) const {
    return jointOf(static_cast<std::size_t>(part.slot));
}

/**
 **/
bool Posed::open(std::size_t slot) const {
    const boost::shared_ptr<scene::item::Item> joint = jointOf(slot);
    return figure->selected() || (joint && joint->selected());
}

};  // namespace v3d::editor::view::figure
