/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/Painting.h>

#include <string>
#include <vector>

#include "Layer.h"

namespace v3d::editor::scene::exchange::painted {

/**
 * The layers of a painting that hold paint, from the back to the front.
 *
 * - The masks that are turned on are multiplied into the alpha, a group's into that of each layer
 *   in it.
 * - A painting of 32 bits is linear, so its colours are encoded as sRGB, in 16 bits. A value above
 *   1 becomes 1.
 * - A blend mode that no slot has becomes normal. A linear dodge is additive.
 * - The tags of a group are those of each layer in it. Of two slots or two skins, the one nearest
 *   the layer counts, and the layer's own is the nearest.
 * - A layer that is tagged to be ignored is left out, and has no line in the notes.
 *
 * @param notes gains a line for each thing the layers do not show as they were painted. That is a
 *        layer with no paint, a blend mode, a group blended as a whole, or what the reader leaves
 *        out
 **/
std::vector<Layer> layersOf(const v3d::image::production::layer::Painting& painting, std::vector<std::string>* notes);

};  // namespace v3d::editor::scene::exchange::painted
