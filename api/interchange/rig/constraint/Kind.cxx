/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Kind.h"

#include <api/animation/constraint/Values.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

namespace v3d::interchange::rig::constraint {

std::optional<Kind::Value> Kind::find(std::string_view field) const {
    using v3d::animation::constraint::Values;
    if (field == "weight") {
        return Value{ .field = field, .index = Values::WEIGHT, .width = 1 };
    }
    if (field == "on") {
        return Value{ .field = field, .index = Values::ON, .width = 0 };
    }
    const auto found = std::ranges::find(values, field, &Value::field);
    return found != values.end() ? std::optional<Value>(*found) : std::nullopt;
}

std::optional<Kind::Value> Kind::number(std::size_t index) const {
    if (index == v3d::animation::constraint::Values::WEIGHT) {
        return find("weight");
    }
    const auto found = std::ranges::find_if(values, [index](const Value& value) { return index >= value.index && index < value.index + value.width; });
    return found != values.end() ? std::optional<Value>(*found) : std::nullopt;
}

std::optional<Kind::Value> Kind::toggle(std::size_t index) const {
    if (index == v3d::animation::constraint::Values::ON) {
        return find("on");
    }
    const auto found = std::ranges::find_if(values, [index](const Value& value) { return value.width == 0 && index == value.index; });
    return found != values.end() ? std::optional<Value>(*found) : std::nullopt;
}

};  // namespace v3d::interchange::rig::constraint
