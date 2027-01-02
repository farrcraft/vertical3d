/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Scene.h>

#include <cstdint>

#include "Made.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 * The axis a mirror image is made across. Its plane is square to the axis.
 **/
enum class Across : std::uint8_t { X, Y, Z };

/**
 * Make the other side of some chains: a mirror image of each joint given and of every joint beneath
 * it.
 *
 * The plane is through the origin of the space the skeleton is in, which is that of the item its
 * topmost joint is beneath, or of the figure for a 2D joint. The image is one of the rests, and it
 * stands at them with no keys.
 *
 * An image is turned so that the same turn poses it as the mirror image, and its bone runs the
 * other way along the joint's axis. That of a 2D joint runs along x as every one does, and a turn
 * the other way poses it as the mirror image.
 *
 * A side in a joint's name is turned, as arm.L becomes arm.R. An image goes beneath the image of
 * the joint above it. The first of a chain goes beneath the joint whose name is the opposite of its
 * parent's, and beneath the same parent when there is none.
 *
 * A constraint that poses only joints that are mirrored is mirrored with them, as
 * constraint::mirrored() says.
 *
 * @param across x or y for a 2D joint
 **/
[[nodiscard]] Made mirror(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, Across across);

};  // namespace v3d::editor::command::chain
