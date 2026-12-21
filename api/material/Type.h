/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace v3d::material {

/**
 * The type of an input's value, by MaterialX's names for the types a material's inputs take. A
 * colour and a vector of the same width hold the same numbers, and differ in that a colour has a
 * colour space.
 **/
enum class Type : std::uint8_t { Boolean, Integer, Float, Color3, Color4, Vector2, Vector3, Vector4, String, Filename };

/** MaterialX's name for a type, such as color3. **/
std::string_view nameOf(Type type);

/** The type MaterialX names so, or none for a name that is not one of a material's types. **/
std::optional<Type> typeNamed(std::string_view name);

/** Whether a type is a colour, which a constant or a texture gives a colour space. **/
bool isColour(Type type);

/** The number of components of a type: one for a scalar, a string or a file name. **/
int widthOf(Type type);

};  // namespace v3d::material
