/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Kind.h"

#include <api/animation/constraint/Values.h>

#include <algorithm>
#include <optional>
#include <string_view>

namespace v3d::asset::media::internal::constraint {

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

};  // namespace v3d::asset::media::internal::constraint
