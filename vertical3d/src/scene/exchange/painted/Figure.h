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
 * Make a figure from the layers of a painted file, in their order, on one joint, which the rig
 * names "root". Each layer has a region, or a traced mesh when it is tagged as one. It is in the
 * slot and the skin that Arrangement gives it.
 *
 * - The middle of the canvas is at the joint, with its top up. A region stands where its layer
 *   lies, and is as large as its pixels at the file's pixels to a unit.
 * - A layer that cannot be traced has a region after all.
 * - A layer's opacity is the alpha of its region's colour, so that the slot's colour is free.
 * - The import's notes name each thing the figure does not show as the file does.
 *
 * @param images the PNG of each layer, by its path from the project's directory
 * @param file the painted file by its whole path, with the canvas's size and no parts
 * @param name what the figure is called
 **/
Import figureOf(const std::vector<Layer>& layers, const std::vector<std::string>& images, const image::File& file, const std::string& name);

};  // namespace v3d::editor::scene::exchange::painted
