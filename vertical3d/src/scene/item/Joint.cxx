/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joint.h"

#include <optional>
#include <string_view>

#include "Item.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

/**
 **/
Joint::Joint() {
}

/**
 **/
Item::Kind Joint::kind() const noexcept {
    return KIND;
}

/**
 **/
Joint::Axis Joint::axis() const noexcept {
    return axis_;
}

/**
 **/
void Joint::axis(Axis axis) noexcept {
    axis_ = axis;
    changed();
}

/**
 **/
glm::vec3 Joint::tip() const noexcept {
    switch (axis_) {
        case Axis::X:
            break;
        case Axis::Y:
            return { 0.0F, length(), 0.0F };
        case Axis::Z:
            return { 0.0F, 0.0F, length() };
        case Axis::MinusX:
            return { -length(), 0.0F, 0.0F };
        case Axis::MinusY:
            return { 0.0F, -length(), 0.0F };
        case Axis::MinusZ:
            return { 0.0F, 0.0F, -length() };
    }
    return { length(), 0.0F, 0.0F };
}

/**
 **/
std::string_view name(Joint::Axis axis) noexcept {
    switch (axis) {
        case Joint::Axis::X:
            return "x";
        case Joint::Axis::Y:
            return "y";
        case Joint::Axis::Z:
            return "z";
        case Joint::Axis::MinusX:
            return "-x";
        case Joint::Axis::MinusY:
            return "-y";
        case Joint::Axis::MinusZ:
            return "-z";
    }
    return {};
}

/**
 **/
std::optional<Joint::Axis> axisNamed(std::string_view text) noexcept {
    for (const Joint::Axis each : Joint::AXES) {
        if (name(each) == text) {
            return each;
        }
    }
    return std::nullopt;
}

};  // namespace v3d::editor::scene::item
