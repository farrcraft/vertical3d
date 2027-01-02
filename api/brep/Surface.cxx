/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Surface.h"

#include <api/type/geometry/AABBox.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "Attributes.h"
#include "BRep.h"
#include "Index.h"
#include "Triangulation.h"
#include "Vertex.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep {

/**
 **/
Surface::Surface(const BRep& mesh, const glm::mat4& placed) {
    positions_.reserve(mesh.vertexCount());
    for (Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        positions_.emplace_back(placed * glm::vec4(mesh.vertex(vertex)->point(), 1.0F));
    }
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const std::vector<std::array<Index, 3>> cut = triangulateFace(mesh, face);
        triangles_.insert(triangles_.end(), cut.begin(), cut.end());
        faces_.insert(faces_.end(), cut.size(), face);
    }
    for (std::size_t triangle = 0; triangle < triangles_.size(); triangle++) {
        order_.push_back(triangle);
    }
    if (!triangles_.empty()) {
        divide(0, triangles_.size());
    }
}

/**
 **/
bool Surface::empty() const noexcept {
    return triangles_.empty();
}

/**
 **/
std::vector<Attributes::Weight> Surface::nearest(const glm::vec3& point) const {
    Found found{ .distance = std::numeric_limits<float>::max(), .triangle = triangles_.size(), .shares = {} };
    search(0, point, nullptr, &found);
    std::vector<Attributes::Weight> shares;
    if (found.triangle == triangles_.size()) {
        return shares;
    }
    for (std::size_t corner = 0; corner < found.shares.size(); corner++) {
        if (found.shares[corner] > 0.0F) {
            shares.push_back({ .part = triangles_[found.triangle][corner], .weight = found.shares[corner] });
        }
    }
    return shares;
}

/**
 **/
std::optional<Surface::Place> Surface::nearest(const glm::vec3& point, float within, const std::vector<bool>& among) const {
    if (triangles_.empty()) {
        return std::nullopt;
    }
    // a place as far as the limit is found too, so the search starts just past it
    const float limit = std::nextafter(within * within, std::numeric_limits<float>::max());
    Found found{ .distance = limit, .triangle = triangles_.size(), .shares = {} };
    search(0, point, &among, &found);
    if (found.triangle == triangles_.size()) {
        return std::nullopt;
    }
    Place place{ .point = glm::vec3(0.0F), .triangle = found.triangle };
    for (std::size_t corner = 0; corner < found.shares.size(); corner++) {
        place.point += positions_[triangles_[found.triangle][corner]] * found.shares[corner];
    }
    return place;
}

/**
 **/
Index Surface::faceNearest(const glm::vec3& point) const {
    Found found{ .distance = std::numeric_limits<float>::max(), .triangle = 0, .shares = {} };
    search(0, point, nullptr, &found);
    return faces_[found.triangle];
}

/**
 **/
const std::vector<glm::vec3>& Surface::positions() const noexcept {
    return positions_;
}

/**
 **/
const std::vector<std::array<Index, 3>>& Surface::triangles() const noexcept {
    return triangles_;
}

/**
 **/
void Surface::divide(std::size_t first, std::size_t count) {
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(std::numeric_limits<float>::lowest());
    for (std::size_t entry = first; entry < first + count; entry++) {
        for (const Index corner : triangles_[order_[entry]]) {
            low = glm::min(low, positions_[corner]);
            high = glm::max(high, positions_[corner]);
        }
    }
    const std::size_t node = nodes_.size();
    nodes_.push_back({ .box = {}, .first = first, .count = count, .second = 0 });
    nodes_[node].box.extents(low, high);
    if (count <= LEAF) {
        return;
    }
    const glm::vec3 size = high - low;
    glm::length_t axis = size.y > size.x ? 1 : 0;
    axis = size.z > size[axis] ? 2 : axis;
    const std::size_t half = count / 2;
    const auto start = order_.begin() + static_cast<std::ptrdiff_t>(first);
    std::nth_element(start, start + static_cast<std::ptrdiff_t>(half), start + static_cast<std::ptrdiff_t>(count),
        [this, axis](std::size_t left, std::size_t right) {
            return std::tuple(middle(left)[axis], left) < std::tuple(middle(right)[axis], right);
        });
    divide(first, half);
    // dividing the first half may have moved the array, so the box is looked up again
    nodes_[node].second = nodes_.size();
    divide(first + half, count - half);
}

/**
 **/
void Surface::search(std::size_t node, const glm::vec3& point, const std::vector<bool>* among, Found* found) const {
    const Node& box = nodes_[node];
    if (box.second == 0) {
        for (std::size_t entry = box.first; entry < box.first + box.count; entry++) {
            if (among == nullptr || (*among)[order_[entry]]) {
                consider(order_[entry], point, found);
            }
        }
        return;
    }
    std::array<std::pair<float, std::size_t>, 2> halves{ { { distanceTo(nodes_[node + 1].box, point), node + 1 },
        { distanceTo(nodes_[box.second].box, point), box.second } } };
    if (halves[1] < halves[0]) {
        std::swap(halves[0], halves[1]);
    }
    for (const auto& [distance, half] : halves) {
        // a box as near as the place found may hold a triangle that comes before its own
        if (distance <= found->distance) {
            search(half, point, among, found);
        }
    }
}

/**
 **/
void Surface::consider(std::size_t triangle, const glm::vec3& point, Found* found) const {
    const std::array<Index, 3>& corners = triangles_[triangle];
    const auto offer = [&](const std::array<float, 3>& shares) {
        const glm::vec3 place = positions_[corners[0]] * shares[0] + positions_[corners[1]] * shares[1] + positions_[corners[2]] * shares[2];
        const glm::vec3 apart = place - point;
        const float distance = glm::dot(apart, apart);
        if (std::tie(distance, triangle) < std::tie(found->distance, found->triangle)) {
            *found = { .distance = distance, .triangle = triangle, .shares = shares };
        }
    };
    // each corner is offered first, so a point at one takes that corner and no other
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        std::array<float, 3> shares{};
        shares[corner] = 1.0F;
        offer(shares);
    }
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        const std::size_t after = (corner + 1) % corners.size();
        const glm::vec3 along = positions_[corners[after]] - positions_[corners[corner]];
        const float share = glm::dot(point - positions_[corners[corner]], along) / glm::dot(along, along);
        if (share > 0.0F && share < 1.0F) {
            std::array<float, 3> shares{};
            shares[corner] = 1.0F - share;
            shares[after] = share;
            offer(shares);
        }
    }
    const glm::vec3 first = positions_[corners[1]] - positions_[corners[0]];
    const glm::vec3 second = positions_[corners[2]] - positions_[corners[0]];
    const glm::vec3 normal = glm::cross(first, second);
    const glm::vec3 to = point - positions_[corners[0]];
    const float area = glm::dot(normal, normal);
    const float shareOfSecond = glm::dot(glm::cross(first, to), normal) / area;
    const float shareOfFirst = glm::dot(glm::cross(to, second), normal) / area;
    if (shareOfFirst > 0.0F && shareOfSecond > 0.0F && shareOfFirst + shareOfSecond < 1.0F) {
        offer({ 1.0F - shareOfFirst - shareOfSecond, shareOfFirst, shareOfSecond });
    }
}

/**
 **/
glm::vec3 Surface::middle(std::size_t triangle) const {
    const std::array<Index, 3>& corners = triangles_[triangle];
    return (positions_[corners[0]] + positions_[corners[1]] + positions_[corners[2]]) / static_cast<float>(corners.size());
}

/**
 **/
float Surface::distanceTo(const v3d::type::geometry::AABBox& box, const glm::vec3& point) {
    const glm::vec3 apart = point - glm::clamp(point, box.min(), box.max());
    return glm::dot(apart, apart);
}

};  // namespace v3d::brep
