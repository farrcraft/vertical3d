/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Values.h"

#include <api/material/Constant.h>
#include <api/material/Type.h>
#include <MaterialXCore/Element.h>
#include <MaterialXCore/Exception.h>
#include <MaterialXCore/Types.h>
#include <MaterialXCore/Value.h>

#include <array>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::material::materialx::internal {

namespace {

namespace mx = MaterialX;

/** A float in the fewest digits that read back as it. **/
std::string shortest(float number) {
    // enough for any float's shortest form, its sign, its exponent and the point
    std::array<char, 32> text {};
    const std::to_chars_result made = std::to_chars(text.data(), text.data() + text.size(), number);
    return std::string(text.data(), made.ptr);
}

std::string joined(const glm::vec4& components, int width) {
    std::string out;
    for (int i = 0; i < width; ++i) {
        out += (i == 0 ? "" : ", ") + shortest(components[i]);
    }
    return out;
}

};  // namespace

glm::vec4 componentsOf(const Value& value) {
    if (const float* number = std::get_if<float>(&value)) {
        return glm::vec4(*number, 0.0F, 0.0F, 0.0F);
    }
    if (const int* whole = std::get_if<int>(&value)) {
        return glm::vec4(static_cast<float>(*whole), 0.0F, 0.0F, 0.0F);
    }
    if (const glm::vec2* pair = std::get_if<glm::vec2>(&value)) {
        return glm::vec4(*pair, 0.0F, 0.0F);
    }
    if (const glm::vec3* triple = std::get_if<glm::vec3>(&value)) {
        return glm::vec4(*triple, 0.0F);
    }
    if (const glm::vec4* quad = std::get_if<glm::vec4>(&value)) {
        return *quad;
    }
    return glm::vec4(0.0F);
}

std::string valueString(const Value& value, Type type) {
    if (const bool* flag = std::get_if<bool>(&value)) {
        return *flag ? "true" : "false";
    }
    if (const int* whole = std::get_if<int>(&value)) {
        return std::to_string(*whole);
    }
    if (const std::string* text = std::get_if<std::string>(&value)) {
        return *text;
    }
    return joined(componentsOf(value), widthOf(type));
}

Value valueFrom(const glm::vec4& components, Type type) {
    switch (widthOf(type)) {
        case 2: return glm::vec2(components);
        case 3: return glm::vec3(components);
        case 4: return components;
        default: return components.x;
    }
}

std::string interopSpace(const std::string& name) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 13> SPACES { {
        { "srgb_texture", "srgb_rec709_scene" }, { "sRGB", "srgb_rec709_scene" }, { "lin_rec709", "lin_rec709_scene" },
        { "g18_rec709", "g18_rec709_scene" }, { "g22_rec709", "g22_rec709_scene" }, { "lin_ap1", "lin_ap1_scene" },
        { "acescg", "lin_ap1_scene" }, { "g22_ap1", "g22_ap1_scene" }, { "lin_adobergb", "lin_adobergb_scene" },
        { "adobergb", "g22_adobergb_scene" }, { "srgb_displayp3", "srgb_p3d65_scene" }, { "lin_displayp3", "lin_p3d65_scene" },
        { "raw", "data" }
    } };
    for (const auto& [named, id] : SPACES) {
        if (name == named) {
            return std::string(id);
        }
    }
    return name;
}

std::optional<Value> valueOf(const MaterialX::ValueElement& element, Type type) {
    if (!element.hasValueString()) {
        return std::nullopt;
    }
    mx::ValuePtr value;
    try {
        value = element.getValue();
    } catch (const mx::Exception&) {
        return std::nullopt;
    }
    if (!value) {
        return std::nullopt;
    }
    switch (type) {
        case Type::Boolean:
            if (value->isA<bool>()) {
                return value->asA<bool>();
            }
            break;
        case Type::Integer:
            if (value->isA<int>()) {
                return value->asA<int>();
            }
            break;
        case Type::Float:
            if (value->isA<float>()) {
                return value->asA<float>();
            }
            break;
        case Type::Vector2:
            if (value->isA<mx::Vector2>()) {
                const mx::Vector2& pair = value->asA<mx::Vector2>();
                return glm::vec2(pair[0], pair[1]);
            }
            break;
        case Type::Color3:
        case Type::Vector3:
            if (value->isA<mx::Color3>()) {
                const mx::Color3& triple = value->asA<mx::Color3>();
                return glm::vec3(triple[0], triple[1], triple[2]);
            }
            if (value->isA<mx::Vector3>()) {
                const mx::Vector3& triple = value->asA<mx::Vector3>();
                return glm::vec3(triple[0], triple[1], triple[2]);
            }
            break;
        case Type::Color4:
        case Type::Vector4:
            if (value->isA<mx::Color4>()) {
                const mx::Color4& quad = value->asA<mx::Color4>();
                return glm::vec4(quad[0], quad[1], quad[2], quad[3]);
            }
            if (value->isA<mx::Vector4>()) {
                const mx::Vector4& quad = value->asA<mx::Vector4>();
                return glm::vec4(quad[0], quad[1], quad[2], quad[3]);
            }
            break;
        case Type::String:
        case Type::Filename:
            if (value->isA<std::string>()) {
                return value->asA<std::string>();
            }
            break;
    }
    return std::nullopt;
}

};  // namespace v3d::material::materialx::internal
