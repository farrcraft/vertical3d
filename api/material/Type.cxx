/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Type.h"

#include <array>
#include <optional>
#include <string_view>
#include <utility>

namespace v3d::material {

namespace {

constexpr std::array<std::pair<Type, std::string_view>, 10> kNames { {
    { Type::Boolean, "boolean" },
    { Type::Integer, "integer" },
    { Type::Float, "float" },
    { Type::Color3, "color3" },
    { Type::Color4, "color4" },
    { Type::Vector2, "vector2" },
    { Type::Vector3, "vector3" },
    { Type::Vector4, "vector4" },
    { Type::String, "string" },
    { Type::Filename, "filename" },
} };

};  // namespace

std::string_view nameOf(Type type) {
    for (const auto& [each, name] : kNames) {
        if (each == type) {
            return name;
        }
    }
    return {};
}

std::optional<Type> typeNamed(std::string_view name) {
    for (const auto& [type, each] : kNames) {
        if (each == name) {
            return type;
        }
    }
    return std::nullopt;
}

bool isColour(Type type) {
    return type == Type::Color3 || type == Type::Color4;
}

int widthOf(Type type) {
    switch (type) {
        case Type::Vector2: return 2;
        case Type::Color3:
        case Type::Vector3: return 3;
        case Type::Color4:
        case Type::Vector4: return 4;
        case Type::Boolean:
        case Type::Integer:
        case Type::Float:
        case Type::String:
        case Type::Filename: return 1;
    }
    return 1;
}

};  // namespace v3d::material
