/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cutting.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::drawn {

namespace {

namespace rig = v3d::animation::rig;
using Polygon = std::vector<rig::PolygonClip::Weights>;

/**
 * The share of a triangle that is as good as none of it, or as the whole when it is what is
 * missing.
 **/
constexpr float SLIVER = 1.0e-4F;

/** How far apart two shares of a corner are the same. **/
constexpr float NEAR_WEIGHT = 1.0e-3F;

/** How far a clip can slip on a part and be the same clip, against the size of the figure. **/
constexpr float NEAR_CLIP = 1.0e-3F;

/** Twice the area of a triangle too flat to be cut, against the square of the figure's size. **/
constexpr float FLAT = 1.0e-10F;

/**
 * From a share of each corner of a triangle to a place, with a third row of ones.
 **/
glm::mat3 placesOf(const std::array<glm::vec2, 3>& corners) {
    return { glm::vec3(corners[0], 1.0F), glm::vec3(corners[1], 1.0F), glm::vec3(corners[2], 1.0F) };
}

/**
 * How much of its triangle a polygon covers, from the shares of its corners.
 **/
float shareOf(const Polygon& polygon) {
    float sum = 0.0F;
    for (std::size_t point = 0; point < polygon.size(); point++) {
        const rig::PolygonClip::Weights& next = polygon[(point + 1) % polygon.size()];
        sum += (polygon[point].x * next.y) - (next.x * polygon[point].y);
    }
    return std::abs(sum);
}

/**
 * Whether two cuts of a triangle have the same corners.
 **/
bool near(const std::vector<Polygon>& one, const std::vector<Polygon>& other) {
    return std::ranges::equal(one, other, [](const Polygon& first, const Polygon& second) {
        return std::ranges::equal(first, second, [](const glm::vec3& at, const glm::vec3& to) { return glm::distance(at, to) <= NEAR_WEIGHT; });
    });
}

};  // namespace

/**
 **/
Cutting Cutting::of(const rig::Part& part, const std::vector<glm::vec2>& polygon, const rig::PolygonClip& clip, float extent) {
    Cutting made{ .polygon = polygon };
    for (std::size_t first = 0; first + 2 < part.indices.size(); first += 3) {
        Triangle triangle{ .corners = { part.positions[part.indices[first]], part.positions[part.indices[first + 1]], part.positions[part.indices[first + 2]] } };
        if (std::abs(glm::determinant(placesOf(triangle.corners))) <= FLAT * extent * extent) {
            triangle.state = State::Flat;
        } else if (clip.active()) {
            clip.cut(triangle.corners, &triangle.kept);
            float share = 0.0F;
            for (const Polygon& kept : triangle.kept) {
                share += shareOf(kept);
            }
            triangle.state = State::Some;
            if (share <= SLIVER) {
                triangle.state = State::None;
            } else if (share >= 1.0F - SLIVER) {
                triangle.state = State::Whole;
            }
        }
        made.triangles.push_back(std::move(triangle));
    }
    return made;
}

/**
 **/
bool Cutting::holds(State state) const {
    return std::ranges::contains(triangles, state, &Triangle::state);
}

/**
 **/
bool Cutting::same(const Cutting& other, float extent) const {
    for (std::size_t each = 0; each < triangles.size(); each++) {
        const Triangle& one = triangles[each];
        const Triangle& two = other.triangles[each];
        if (one.state == State::Flat || two.state == State::Flat) {
            continue;
        }
        if (one.state != two.state || (one.state == State::Some && !near(one.kept, two.kept) && !follows(each, other, extent))) {
            return false;
        }
    }
    return true;
}

/**
 **/
bool Cutting::follows(std::size_t triangle, const Cutting& other, float extent) const {
    if (polygon.size() != other.polygon.size()) {
        return false;
    }
    const glm::mat3 moved = placesOf(other.triangles[triangle].corners) * glm::inverse(placesOf(triangles[triangle].corners));
    for (std::size_t point = 0; point < polygon.size(); point++) {
        if (glm::distance(glm::vec2(moved * glm::vec3(polygon[point], 1.0F)), other.polygon[point]) > NEAR_CLIP * extent) {
            return false;
        }
    }
    return true;
}

};  // namespace v3d::editor::scene::exchange::drawn
