/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/chain/Images.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>

#include <optional>

namespace v3d::editor::command::constraint {

/**
 * A scene's constraints with a mirror image of each that poses only joints that have images. An
 * image comes straight after its original, and the side in its name is turned.
 *
 * It poses the images of the joints. It follows the image of what the original follows, or the
 * item of the same kind whose name is the opposite. It follows the same item as the original when
 * there is neither.
 *
 * An offset and the directions of an aim are mirrored too, so the images are posed as the mirror
 * image. No curve drives the numbers.
 *
 * @param images the joints' images. Each is given its document id when there is a constraint to
 *        mirror
 * @return the constraints, or nothing when none is mirrored
 **/
std::optional<scene::constraint::List> mirrored(scene::Scene* scene, const chain::Images& images);

};  // namespace v3d::editor::command::constraint
