/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Constant.h>
#include <api/material/Type.h>
#include <MaterialXCore/Element.h>

#include <optional>
#include <string>

#include <glm/vec4.hpp>

namespace v3d::material::materialx::internal {

/**
 * A value as MaterialX's text writes one of a type: its components apart by a comma and a space,
 * each as few digits as read back as the same float.
 **/
std::string valueString(const Value& value, Type type);

/**
 * MaterialX's attributes for where a graph shows a node: across and down, in the size of a node.
 **/
inline constexpr const char* kAcross = "xpos";
inline constexpr const char* kDown = "ypos";

/** The value of a type whose components are the first of four, as a scale or a bias holds them. **/
Value valueFrom(const glm::vec4& components, Type type);

/** The components of a number, a colour or a vector, the rest zero. **/
glm::vec4 componentsOf(const Value& value);

/**
 * A colour space's ASWF Color Interop Forum id, by the name MaterialX's documents give the space,
 * such as srgb_rec709_scene for srgb_texture. A name that is not one of MaterialX's is kept.
 **/
std::string interopSpace(const std::string& name);

/** The value an element of MaterialX gives, of a type, or none when it gives none of that type. **/
std::optional<Value> valueOf(const MaterialX::ValueElement& element, Type type);

};  // namespace v3d::material::materialx::internal
