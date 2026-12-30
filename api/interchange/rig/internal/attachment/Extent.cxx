/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Extent.h"

#include <api/interchange/rig/Fields.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <boost/json.hpp>
#include <glm/glm.hpp>

namespace v3d::interchange::rig::internal::attachment {

namespace {

// how far a uv may be past the rectangle's edge and still be on it
constexpr float TOLERANCE = 1e-4F;

/**
 * The least and greatest uvs of a run of them, two floats a point.
 **/
Extent spanOf(const std::vector<float>& uvs) {
    Extent span{ .min = glm::vec2(std::numeric_limits<float>::max()), .max = glm::vec2(std::numeric_limits<float>::lowest()) };
    for (std::size_t at = 0; at + 1 < uvs.size(); at += 2) {
        span.min = glm::min(span.min, glm::vec2(uvs[at], uvs[at + 1]));
        span.max = glm::max(span.max, glm::vec2(uvs[at], uvs[at + 1]));
    }
    return span;
}

};  // namespace

std::expected<Extent, v3d::type::Failure> Extent::of(const boost::json::object& fields, const std::vector<float>& uvs, const std::string& what) {
    const Extent span = spanOf(uvs);
    const boost::json::value* given = fields.if_contains("rectangle");
    if (given == nullptr) {
        return span;
    }
    const std::string named = what + "'s rectangle";
    if (!given->is_object()) {
        return v3d::type::fail(named + " is not an object");
    }
    const Read<std::optional<std::vector<float>>> low = numbers(given->as_object(), "min", 2, named);
    const Read<std::optional<std::vector<float>>> high = numbers(given->as_object(), "max", 2, named);
    if (const std::optional<v3d::type::Failure> failure = failed(low, high)) {
        return std::unexpected(*failure);
    }
    if (!*low || !*high) {
        return v3d::type::fail(named + " has no " + (!*low ? "min" : "max"));
    }
    const Extent extent{ .min = glm::vec2((**low)[0], (**low)[1]), .max = glm::vec2((**high)[0], (**high)[1]) };
    if (!glm::all(glm::lessThan(extent.min, extent.max))) {
        return v3d::type::fail(named + " is empty");
    }
    if (glm::any(glm::lessThan(span.min, extent.min - TOLERANCE)) || glm::any(glm::greaterThan(span.max, extent.max + TOLERANCE))) {
        return v3d::type::fail(named + " does not hold all of its uvs");
    }
    return extent;
}

glm::vec2 Extent::across(glm::vec2 uv) const {
    const glm::vec2 size = max - min;
    return { size.x > 0.0F ? (uv.x - min.x) / size.x : 0.0F, size.y > 0.0F ? (uv.y - min.y) / size.y : 0.0F };
}

};  // namespace v3d::interchange::rig::internal::attachment
