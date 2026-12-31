/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/image/File.h>

#include <string>
#include <vector>

#include "Layer.h"

namespace v3d::editor::scene::exchange::painted {

/**
 * Make a figure from the layers of a painted file: a slot and a region for each, in their order,
 * on one joint, which the rig names "root".
 *
 * - The middle of the canvas is at the joint, with its top up. A region stands where its layer
 *   lies, and is as large as its pixels at the file's pixels to a unit.
 * - A hidden layer has its region in a slot that shows nothing.
 * - A layer's opacity is the alpha of its region's colour, so that the slot's colour is free.
 * - A slot and its region are named after the layer. A name that is taken gains a number.
 *
 * @param images the PNG of each layer, by its path from the project's directory
 * @param file the painted file by its whole path, with the canvas's size and no parts
 * @param name what the figure is called
 **/
Import figureOf(const std::vector<Layer>& layers, const std::vector<std::string>& images, const image::File& file, const std::string& name);

};  // namespace v3d::editor::scene::exchange::painted
