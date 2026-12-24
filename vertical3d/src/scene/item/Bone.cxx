/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bone.h"

#include "Item.h"

#include <api/type/Transform.h>

#include <cmath>

#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

/**
 **/
Bone::Bone() {
}

/**
 **/
bool Bone::valid(const v3d::type::Transform& rest) noexcept {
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
bool Bone::valid(float length) noexcept {
    return std::isfinite(length) && length >= 0.0F;
}

/**
 **/
const v3d::type::Transform& Bone::rest() const noexcept {
    return rest_;
}

/**
 **/
void Bone::rest(const v3d::type::Transform& rest) noexcept {
    rest_ = rest;
    changed();
}

/**
 **/
float Bone::length() const noexcept {
    return length_;
}

/**
 **/
void Bone::length(float length) noexcept {
    length_ = length;
    changed();
}

/**
 **/
const Bone* asBone(const Item& item) noexcept {
    return item.kind() == Item::Kind::Joint ? static_cast<const Bone*>(&item) : nullptr;
}

/**
 **/
Bone* asBone(Item* item) noexcept {
    return item != nullptr && item->kind() == Item::Kind::Joint ? static_cast<Bone*>(item) : nullptr;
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
