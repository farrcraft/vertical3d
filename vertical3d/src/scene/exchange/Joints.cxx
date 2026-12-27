/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>

#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/ext/vector_common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange {

namespace {

/**
 * The axis of a joint's own nearest to a place in its space.
 **/
item::Joint::Axis axisTo(const glm::vec3& place) {
    const glm::vec3 size = glm::abs(place);
    if (size.x >= size.y && size.x >= size.z) {
        return place.x < 0.0F ? item::Joint::Axis::MinusX : item::Joint::Axis::X;
    }
    if (size.y >= size.z) {
        return place.y < 0.0F ? item::Joint::Axis::MinusY : item::Joint::Axis::Y;
    }
    return place.z < 0.0F ? item::Joint::Axis::MinusZ : item::Joint::Axis::Z;
}

};  // namespace

/**
 **/
void placeAt(item::Item* item, const v3d::type::Transform& placement) {
    if (item->kind() != item::Item::Kind::Joint) {
        item->placement(placement);
        return;
    }
    auto* const joint = static_cast<item::Joint*>(item);
    if (item::Joint::valid(placement)) {
        joint->rest(placement);
        return;
    }
    v3d::type::Transform rest = placement;
    for (glm::length_t axis = 0; axis < 3; axis++) {
        rest.scale[axis] = rest.scale[axis] == 0.0F ? 1.0F : rest.scale[axis];
    }
    if (!item::Joint::valid(rest)) {
        rest = v3d::type::Transform();
    }
    joint->rest(rest);
    joint->placement(item::fromRest(rest, placement));
}

/**
 **/
v3d::type::Transform restOf(const item::Item& item) {
    const auto* const joint = item.kind() == item::Item::Kind::Joint ? static_cast<const item::Joint*>(&item) : nullptr;
    return joint != nullptr ? joint->rest() : v3d::type::Transform();
}

/**
 **/
void lengthen(const std::vector<boost::shared_ptr<item::Item>>& items, const std::vector<std::optional<std::size_t>>& parents) {
    const auto above = [&items, &parents](std::size_t index) {
        return parents[index] ? item::as<item::Joint>(items[*parents[index]]) : boost::shared_ptr<item::Joint>();
    };
    // where the first joint beneath each one rests
    std::vector<std::optional<glm::vec3>> tips(items.size());
    for (std::size_t index = 0; index < items.size(); index++) {
        if (item::as<item::Joint>(items[index]) && above(index) && !tips[*parents[index]]) {
            const glm::vec3 place = restOf(*items[index]).position;
            if (const float length = glm::length(place); std::isfinite(length) && length > 0.0F) {
                tips[*parents[index]] = place;
            }
        }
    }
    for (std::size_t index = 0; index < items.size(); index++) {
        const boost::shared_ptr<item::Joint> joint = item::as<item::Joint>(items[index]);
        if (!joint) {
            continue;
        }
        if (tips[index]) {
            joint->length(glm::length(*tips[index]));
            joint->axis(axisTo(*tips[index]));
        } else if (const boost::shared_ptr<item::Joint> parent = above(index)) {
            joint->length(parent->length());
            joint->axis(parent->axis());
        }
    }
}

};  // namespace v3d::editor::scene::exchange
