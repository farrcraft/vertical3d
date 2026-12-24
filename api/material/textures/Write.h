/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/material/Material.h>
#include <api/material/textures/Destination.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Written.h>
#include <api/type/Failure.h>

#include <expected>

namespace v3d::material::textures {

/**
 * Write the textures of a material's surface as a texture set, named and packed as a preset has it.
 *
 * - An image is written when a texture feeds one of its channels, once for each tile the textures
 *   have. Another of its channels holds the constant the material gives its input, or the input's
 *   default. One no input takes is white.
 * - A colour is converted into the preset's space, or the one the configuration's file rules name
 *   for the file. It is read back in that space. A normal map's green is turned to the preset's
 *   convention, and a texture's scale, bias and normal scale are worked into the image.
 * - An image takes the deepest type among its textures. An exr or an hdr takes halves at least.
 * - What a set cannot hold is noted. That is an input the preset has no image for, one fed by a
 *   pattern or an attribute, a constant with no image, and a texture's placement.
 *
 * Every image is made before the first is written, so a failure to make one writes none.
 *
 * @param material the material whose surface is written
 * @param preset how the set's images are named and packed
 * @param destination the directory, which is made when it is missing, and the set's name
 * @param colours the configuration the colours are converted through
 * @return what was written, or why the set was not. The surface has to be OpenPBR Surface, with a
 *         texture that feeds an image of the preset's. Two images packed into one have to be of
 *         one size. A file may fail to be read or written, and a colour space to be converted
 **/
[[nodiscard]] std::expected<Written, v3d::type::Failure> write(const Material& material, const Preset& preset, const Destination& destination,
    const v3d::colour::Config& colours);

};  // namespace v3d::material::textures
