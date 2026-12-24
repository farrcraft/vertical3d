/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Constant.h"

#include <string>
#include <variant>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Type.h"

namespace v3d::material {

bool holds(const Value& value, Type type) {
    switch (type) {
        case Type::Boolean: return std::holds_alternative<bool>(value);
        case Type::Integer: return std::holds_alternative<int>(value);
        case Type::Float: return std::holds_alternative<float>(value);
        case Type::Vector2: return std::holds_alternative<glm::vec2>(value);
        case Type::Color3:
        case Type::Vector3: return std::holds_alternative<glm::vec3>(value);
        case Type::Color4:
        case Type::Vector4: return std::holds_alternative<glm::vec4>(value);
        case Type::String:
        case Type::Filename: return std::holds_alternative<std::string>(value);
    }
    return false;
}

};  // namespace v3d::material
