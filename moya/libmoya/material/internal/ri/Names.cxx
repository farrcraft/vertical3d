/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/internal/ri/Names.h>

#include <optional>
#include <string>
#include <string_view>

namespace v3d::moya::material::internal::ri {

namespace {

constexpr std::string_view kPrefix = "ND_ri_";

std::string_view suffixOf(RiRole role) {
    switch (role) {
        case RiRole::Surface: return "_surfaceshader";
        case RiRole::Displacement: return "_displacementshader";
        case RiRole::Translation: return "_to_open_pbr_surface";
    }
    return {};
}

};  // namespace

std::string riDefinition(std::string_view shader, RiRole role) {
    std::string out(kPrefix);
    out += shader;
    out += suffixOf(role);
    return out;
}

std::optional<std::string> riShaderOf(std::string_view definition, RiRole role) {
    const std::string_view suffix = suffixOf(role);
    if (definition.size() <= kPrefix.size() + suffix.size() || !definition.starts_with(kPrefix) || !definition.ends_with(suffix)) {
        return std::nullopt;
    }
    return std::string(definition.substr(kPrefix.size(), definition.size() - kPrefix.size() - suffix.size()));
}

};  // namespace v3d::moya::material::internal::ri
