/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Points.h"

#include <vertical3d/src/scene/item/flat/Binds.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

/**
 * The inverse of a matrix, or one that changes nothing for a matrix that has none.
 **/
glm::mat3 inverted(const glm::mat3& matrix) {
    return item::flat::placing(matrix) ? item::flat::undone(matrix) : glm::mat3(1.0F);
}

/**
 * The matrix a file binds a joint with, if it gives one.
 **/
std::optional<glm::mat3> given(const Points::Vertices& vertices, std::uint16_t joint) {
    const auto found = std::ranges::find(vertices.binds, joint, &Points::Vertices::Bind::joint);
    return found == vertices.binds.end() ? std::nullopt : std::optional<glm::mat3>(found->matrix);
}

/**
 * The shares of one point with each joint once, and none that is nothing.
 **/
Points::Shares summed(const Points::Shares& read) {
    std::map<std::uint16_t, float> weights;
    for (const Points::Vertices::Influence& each : read) {
        if (std::isfinite(each.weight) && each.weight > 0.0F) {
            weights[each.joint] += each.weight;
        }
    }
    Points::Shares shares;
    for (const auto& [joint, weight] : weights) {
        shares.push_back({ .joint = joint, .weight = std::min(weight, 1.0F) });
    }
    return shares;
}

};  // namespace

/**
 **/
Points Points::of(const Vertices& vertices, std::uint16_t joint, const std::vector<glm::mat3>& setup) {
    Points made;
    const bool weighted = !vertices.influences.empty();
    const glm::mat3 own = weighted ? given(vertices, joint).value_or(inverted(setup[joint])) : inverted(setup[joint]);
    made.standing = item::flat::placing(own) ? own : glm::mat3(1.0F);
    made.positions.reserve(vertices.positions.size());
    for (const glm::vec2& position : vertices.positions) {
        made.positions.emplace_back(made.standing * glm::vec3(position, 1.0F));
    }
    if (!weighted) {
        return made;
    }

    // whether a point follows each joint that is bound
    std::map<std::uint16_t, bool> bound;
    for (const Vertices::Bind& bind : vertices.binds) {
        bound.emplace(bind.joint, false);
    }
    for (const Shares& read : vertices.influences) {
        made.shares.push_back(summed(read));
        for (const Vertices::Influence& each : made.shares.back()) {
            bound[each.joint] = true;
        }
    }
    const glm::mat3 back = item::flat::undone(made.standing);
    for (const auto& [each, followed] : bound) {
        const glm::mat3 matrix = each == joint ? glm::mat3(1.0F) : given(vertices, each).value_or(inverted(setup[each])) * back;
        if (followed || item::flat::placing(matrix)) {
            made.binds.push_back({ .joint = each, .matrix = matrix });
        }
    }
    return made;
}

/**
 **/
glm::vec2 Points::offset(const glm::vec2& read) const {
    return glm::mat2(standing) * read;
}

};  // namespace v3d::editor::scene::exchange::cutout
