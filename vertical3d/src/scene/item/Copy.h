/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Item.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item {

/**
 * Another item of the same kind, with everything the item holds: its name, its placement, where it
 * is shown, and what its kind has. A mesh's or a curve's geometry is copied too, so an edit of
 * either item leaves the other alone.
 *
 * The copy has no document id and is not selected. A figure's slots and a mesh's deformers have
 * document ids of their own, which the copy holds as they were. The caller gives it others.
 **/
boost::shared_ptr<Item> copyOf(const Item& item);

};  // namespace v3d::editor::scene::item
