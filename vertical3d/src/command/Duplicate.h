/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Scene.h>

#include "Insert.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Copies of some items and of everything beneath them, each beneath the parent of its original and
 * where the original is. The copies become the selection.
 *
 * A copy has what its original has: its values, its curves, and geometry of its own. Its materials
 * and the images a figure shows are the scene's, and the copy uses the same ones. A figure is
 * copied with its slots, attachments and skins, and its joints keep their names in the rig. Slots
 * that stand on a joint are copied with it, in front of the figure's others. The skin of a copied
 * mesh item follows the copies of the joints copied with it, and the originals of the others.
 *
 * @return the change, which redo() makes, or an empty pointer when no item is in the scene
 **/
boost::shared_ptr<Insert> duplicate(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items);

};  // namespace v3d::editor::command
