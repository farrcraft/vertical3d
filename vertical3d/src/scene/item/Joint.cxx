/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joint.h"

#include <api/type/Transform.h>

#include <cmath>
#include <optional>
#include <string_view>

#include "Item.h"

#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_geometric.hpp>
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
bool Joint::valid(const v3d::type::Transform& rest) noexcept {
    for (int axis = 0; axis < 3; axis++) {
        if (!std::isfinite(rest.position[axis]) || !std::isfinite(rest.scale[axis]) || rest.scale[axis] == 0.0F) {
            return false;
        }
    }
    const float turn = glm::length(rest.rotation);
    return std::isfinite(turn) && turn > 0.0F;
}

/**
 **/
const v3d::type::Transform& Joint::rest() const noexcept {
    return rest_;
}

/**
 **/
void Joint::rest(const v3d::type::Transform& rest) noexcept {
    rest_ = rest;
    changed();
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
    return along(axis_) * length();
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

/**
 **/
glm::vec3 along(Joint::Axis axis) noexcept {
    switch (axis) {
        case Joint::Axis::X:
            break;
        case Joint::Axis::Y:
            return { 0.0F, 1.0F, 0.0F };
        case Joint::Axis::Z:
            return { 0.0F, 0.0F, 1.0F };
        case Joint::Axis::MinusX:
            return { -1.0F, 0.0F, 0.0F };
        case Joint::Axis::MinusY:
            return { 0.0F, -1.0F, 0.0F };
        case Joint::Axis::MinusZ:
            return { 0.0F, 0.0F, -1.0F };
    }
    return { 1.0F, 0.0F, 0.0F };
}

/**
 **/
v3d::type::Transform posed(const v3d::type::Transform& rest, const v3d::type::Transform& own) {
    return { .position = rest.position + own.position, .rotation = glm::normalize(rest.rotation * own.rotation), .scale = rest.scale * own.scale };
}

/**
 **/
v3d::type::Transform fromRest(const v3d::type::Transform& rest, const v3d::type::Transform& stands) {
    return { .position = stands.position - rest.position, .rotation = glm::normalize(glm::inverse(rest.rotation) * stands.rotation),
        .scale = stands.scale / rest.scale };
}

/**
 **/
v3d::type::Transform restFor(const v3d::type::Transform& rest, const v3d::type::Transform& own, const v3d::type::Transform& stands) {
    v3d::type::Transform made{ .position = stands.position - own.position, .rotation = glm::normalize(stands.rotation * glm::inverse(own.rotation)),
        .scale = rest.scale };
    for (int axis = 0; axis < 3; axis++) {
        const float scale = stands.scale[axis] / own.scale[axis];
        if (std::isfinite(scale) && scale != 0.0F) {
            made.scale[axis] = scale;
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::item
