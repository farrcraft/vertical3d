/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string_view>
#include <variant>

#include "Attribute.h"
#include "Constant.h"
#include "Output.h"
#include "Texture.h"

namespace v3d::material {

/** What feeds an input. **/
using Input = std::variant<Constant, Texture, Attribute, Output>;

/**
 * Whether an input of a name is a normal, which a texture feeds as a normal map: one whose name is
 * normal or ends in _normal, such as OpenPBR's geometry_normal and geometry_coat_normal.
 **/
bool isNormal(std::string_view input);

};  // namespace v3d::material
