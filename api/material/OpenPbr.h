/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <span>
#include <string_view>

#include "Constant.h"
#include "Type.h"

namespace v3d::material {

/** OpenPBR Surface's definition in MaterialX, which a material's surface is by default. **/
inline constexpr std::string_view kOpenPbrSurface = "ND_open_pbr_surface_surfaceshader";

/** The version of OpenPBR Surface that the table of its inputs is, as MaterialX numbers it. **/
inline constexpr std::string_view kOpenPbrVersion = "1.1.1";

/**
 * An input of OpenPBR Surface, as its specification and MaterialX's definition of it give it.
 *
 * value is the default. A normal or a tangent has none, and takes the shading point's own, which
 * geometry names as MaterialX does: Nworld or Tworld. A value below minimum or above maximum is
 * outside the model's range, and either may be absent. softMinimum and softMaximum bound the
 * values an artist usually sets, as a slider's ends. Each bound applies to every component of a
 * colour. label is the input's name for a person, and lobe the group of inputs it belongs to,
 * such as Base, Coat or Thin Film.
 **/
struct Parameter {
    std::string_view name {};
    Type type = Type::Float;
    Value value = 0.0F;
    std::string_view geometry {};
    std::optional<float> minimum {};
    std::optional<float> maximum {};
    std::optional<float> softMinimum {};
    std::optional<float> softMaximum {};
    bool uniform = false;
    std::string_view label {};
    std::string_view lobe {};
};

/** Every input of OpenPBR Surface, in the order of its specification. **/
std::span<const Parameter> openPbr();

/** The input of OpenPBR Surface named so, or nothing for a name that is not one. **/
const Parameter* openPbrInput(std::string_view name);

};  // namespace v3d::material
