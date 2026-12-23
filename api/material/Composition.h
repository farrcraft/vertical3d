/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <map>
#include <optional>
#include <string>

#include "Input.h"
#include "Texture.h"

namespace v3d::material {

/**
 * An image to be made from a material's textures, in the form a file holds it: its colour from one
 * texture, and each of its channels from another or from a number.
 *
 * colour is read into red, green and blue, with its scale and bias worked in as linear light, and
 * converted into colourSpace. When normal holds it is a normal map instead, whose green is turned
 * to point up and whose normal scale is worked in. channels gives a channel its own values: one
 * channel of a texture, with its scale and bias, or a float for every pixel. It stands before the
 * colour's own. A channel that nothing gives is one.
 *
 * A texture's placement and its wrapping are not the image's. Each file is one tile, so none
 * holds `<UDIM>`.
 **/
struct Composition {
    std::optional<Texture> colour {};
    bool normal = false;
    std::map<Texture::Channel, Input> channels {};
    std::string colourSpace {};

    bool operator==(const Composition&) const = default;
};

};  // namespace v3d::material
