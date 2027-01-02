/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>

#include <cstdint>
#include <string>
#include <vector>

#include "Layer.h"

namespace v3d::editor::scene::exchange::painted {

/**
 * What shows a layer: a mesh when it is tagged as one and can be traced, and a region otherwise. It
 * stands where the layer lies on a canvas whose middle is at the origin, with its top up. It is as
 * large as the layer's pixels at the file's pixels to a unit, and the layer's opacity is the alpha
 * of its colour.
 *
 * @param part the id of the layer's part
 * @param file the painted file, with the canvas's size
 * @param notes gains a line for a layer that is a region because it cannot be traced, and for one
 *        whose mesh leaves specks of paint out
 **/
item::flat::Attachment::Shape shapeOf(const Layer& layer, std::int64_t part, const image::File& file, std::vector<std::string>* notes);

};  // namespace v3d::editor::scene::exchange::painted
