/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace v3d::moya::material::internal::ri {

/**
 * What a MaterialX definition of an RI shader is: the shader as a surface, as a displacement, or
 * the translation of its surface into OpenPBR's inputs.
 **/
enum class RiRole : std::uint8_t { Surface, Displacement, Translation };

/**
 * The name of an RI shader's definition in a role: ND_ri_<shader>_surfaceshader,
 * ND_ri_<shader>_displacementshader or ND_ri_<shader>_to_open_pbr_surface.
 **/
std::string riDefinition(std::string_view shader, RiRole role);

/**
 * The RI shader a definition's name is the definition of in a role, or nothing when it is not
 * one. The shader's name is not empty.
 **/
std::optional<std::string> riShaderOf(std::string_view definition, RiRole role);

};  // namespace v3d::moya::material::internal::ri
