/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/material/Composition.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>

#include <glm/vec3.hpp>

namespace v3d::material::textures {

/**
 * Make the image a composition describes, as a PNG.
 *
 * - It is as large as the largest of its textures, and a smaller one is stretched over it. It has
 *   8 bits a channel when each of them has, and 16 otherwise.
 * - It has an alpha when the composition gives one.
 * - A colour that names no space is in the one its file states, or else sRGB. One in data is in
 *   the working space.
 * - A PNG holds 0 to 1, so a value outside is held to the nearer end.
 *
 * @param composition the textures and numbers the image is made from
 * @param colours the configuration the colour is converted through
 * @return the PNG's bytes, or why it was not made: the composition reads no texture, a file cannot
 *         be read, or a colour space cannot be converted
 **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> compose(const Composition& composition, const v3d::colour::Config& colours);

/**
 * A colour in linear Rec. 709, from one in a space.
 *
 * @param colour the colour, in the space
 * @param space a colour space's name, role, alias or Color Interop Forum ID, or empty for the
 *        working space, which a colour in data is in too
 * @param colours the configuration the colour is converted through
 * @return the colour, or why the space cannot be converted
 **/
[[nodiscard]] std::expected<glm::vec3, v3d::type::Failure> toRec709(const glm::vec3& colour, const std::string& space, const v3d::colour::Config& colours);

};  // namespace v3d::material::textures
