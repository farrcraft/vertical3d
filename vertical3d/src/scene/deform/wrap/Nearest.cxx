/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Nearest.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <numeric>
#include <ranges>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "Binding.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 **/
Nearest::Nearest(std::span<const glm::vec3> positions, const std::vector<Triangle>& triangles) :
    positions_(positions),
    triangles_(triangles),
    order_(triangles.size()) {
    std::iota(order_.begin(), order_.end(), std::size_t{ 0 });
    divide(0, order_.size());
}

/**
 **/
Binding::Place Nearest::to(const glm::vec3& point) const {
    Found found;
    search(0, glm::dvec3(point), &found);
    Binding::Place place{ .corners = triangles_[found.triangle] };
    std::ranges::transform(found.shares, place.shares.begin(), [](double share) { return static_cast<float>(share); });
    return place;
}

/**
 **/
void Nearest::divide(std::size_t first, std::size_t count) {
    Box made{ .low = glm::dvec3(std::numeric_limits<double>::max()), .high = glm::dvec3(std::numeric_limits<double>::lowest()), .first = first, .count = count };
    for (const std::size_t triangle : std::span(order_).subspan(first, count)) {
        for (std::size_t each = 0; each < 3; each++) {
            made.low = glm::min(made.low, corner(triangle, each));
            made.high = glm::max(made.high, corner(triangle, each));
        }
    }
    const std::size_t at = boxes_.size();
    boxes_.push_back(made);
    if (count <= LEAF) {
        return;
    }
    const glm::dvec3 size = made.high - made.low;
    glm::length_t axis = size.y > size.x ? 1 : 0;
    axis = size.z > size[axis] ? 2 : axis;
    const std::size_t half = count / 2;
    const auto run = std::ranges::subrange(order_.begin() + static_cast<std::ptrdiff_t>(first), order_.begin() + static_cast<std::ptrdiff_t>(first + count));
    std::ranges::nth_element(run, run.begin() + static_cast<std::ptrdiff_t>(half), std::ranges::less{}, [this, axis](std::size_t triangle) {
        return std::pair(corner(triangle, 0)[axis] + corner(triangle, 1)[axis] + corner(triangle, 2)[axis], triangle);
    });
    divide(first, half);
    // dividing the first half moves the array, so the box is found again by its place
    boxes_[at].second = boxes_.size();
    divide(first + half, count - half);
}

/**
 **/
void Nearest::search(std::size_t box, const glm::dvec3& point, Found* found) const {
    const Box& held = boxes_[box];
    if (held.second == 0) {
        for (const std::size_t triangle : std::span(order_).subspan(held.first, held.count)) {
            consider(triangle, point, found);
        }
        return;
    }
    const auto distance = [this, &point](std::size_t each) {
        const glm::dvec3 apart = point - glm::clamp(point, boxes_[each].low, boxes_[each].high);
        return glm::dot(apart, apart);
    };
    std::array<std::pair<double, std::size_t>, 2> halves{ { { distance(box + 1), box + 1 }, { distance(held.second), held.second } } };
    if (halves[1] < halves[0]) {
        std::swap(halves[0], halves[1]);
    }
    for (const auto& [away, half] : halves) {
        // a box as near as the place found can hold a triangle that comes before its own
        if (away <= found->distance) {
            search(half, point, found);
        }
    }
}

/**
 **/
void Nearest::consider(std::size_t triangle, const glm::dvec3& point, Found* found) const {
    const std::array<glm::dvec3, 3> corners{ corner(triangle, 0), corner(triangle, 1), corner(triangle, 2) };
    const auto offer = [&](const std::array<double, 3>& shares) {
        const glm::dvec3 apart = (corners[0] * shares[0]) + (corners[1] * shares[1]) + (corners[2] * shares[2]) - point;
        const double distance = glm::dot(apart, apart);
        if (std::tie(distance, triangle) < std::tie(found->distance, found->triangle)) {
            *found = { .distance = distance, .triangle = triangle, .shares = shares };
        }
    };
    // the nearest place is on a side, or it is inside, straight below the point
    for (std::size_t from = 0; from < 3; from++) {
        const std::size_t next = (from + 1) % 3;
        const glm::dvec3 along = corners[next] - corners[from];
        const double length = glm::dot(along, along);
        const double share = length > 0.0 ? glm::clamp(glm::dot(point - corners[from], along) / length, 0.0, 1.0) : 0.0;
        std::array<double, 3> shares{};
        shares[from] = 1.0 - share;
        shares[next] = share;
        offer(shares);
    }
    const glm::dvec3 first = corners[1] - corners[0];
    const glm::dvec3 second = corners[2] - corners[0];
    const glm::dvec3 normal = glm::cross(first, second);
    const double area = glm::dot(normal, normal);
    if (area > 0.0) {
        const glm::dvec3 to = point - corners[0];
        const double one = glm::dot(glm::cross(to, second), normal) / area;
        const double other = glm::dot(glm::cross(first, to), normal) / area;
        if (one > 0.0 && other > 0.0 && one + other < 1.0) {
            offer({ 1.0 - one - other, one, other });
        }
    }
}

/**
 **/
glm::dvec3 Nearest::corner(std::size_t triangle, std::size_t corner) const {
    return { positions_[triangles_[triangle][corner]] };
}

};  // namespace v3d::editor::scene::deform::wrap
