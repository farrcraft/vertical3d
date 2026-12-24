/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <variant>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Type.h"

namespace v3d::material {

/**
 * A value of one of the types. A colour of three is a glm::vec3, as a vector of three is, and the
 * type an input declares tells them apart.
 **/
using Value = std::variant<bool, int, float, glm::vec2, glm::vec3, glm::vec4, std::string>;

/** Whether a value can be of a type: its alternative is the one the type holds. **/
bool holds(const Value& value, Type type);

/**
 * A value set on an input. A colour's space is named by the ASWF Color Interop Forum's ids, such
 * as lin_ap1_scene or srgb_rec709_scene, and an empty space is the working space of whatever
 * evaluates the material.
 **/
struct Constant {
    Type type = Type::Float;
    Value value = 0.0F;
    std::string colourSpace {};

    bool operator==(const Constant&) const = default;
};

};  // namespace v3d::material
