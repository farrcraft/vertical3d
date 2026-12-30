/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cells.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/ext/vector_int3.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::internal {

/**
 **/
Cells::Cells(const std::vector<glm::vec3>& points, const std::vector<Triangle>& triangles, std::uint32_t resolution) {
    glm::dvec3 low(std::numeric_limits<double>::max());
    glm::dvec3 high(std::numeric_limits<double>::lowest());
    for (const glm::vec3& point : points) {
        low = glm::min(low, glm::dvec3(point));
        high = glm::max(high, glm::dvec3(point));
    }
    middle_ = (low + high) / 2.0;
    const glm::dvec3 extent = high - low;
    // a little wider than the mesh, so that a point on its far side is still in the last cell
    width_ = std::max({ extent.x, extent.y, extent.z }) * (1.0 + REACH) / static_cast<double>(resolution);
    for (glm::length_t axis = 0; axis < AXES; axis++) {
        const double needed = std::ceil((extent[axis] / width_) + REACH);
        size_[axis] = static_cast<int>(std::clamp(needed, 1.0, static_cast<double>(resolution))) + 2;  // checked: held within 1 and the resolution
    }
    strides_ = glm::ivec3(1, size_.x, size_.x * size_.y);
    solid_.assign(static_cast<std::size_t>(size_.x) * static_cast<std::size_t>(size_.y) * static_cast<std::size_t>(size_.z), 0);

    std::vector<Corners> placed;
    placed.reserve(triangles.size());
    for (const Triangle& triangle : triangles) {
        placed.push_back({ toGrid(points[triangle[0]]), toGrid(points[triangle[1]]), toGrid(points[triangle[2]]) });
    }
    std::vector<std::uint8_t> votes(solid_.size(), 0);
    for (glm::length_t axis = 0; axis < AXES; axis++) {
        std::vector<Crossing> crossings;
        for (const Corners& corners : placed) {
            cross(corners, axis, &crossings);
        }
        enclose(&crossings, axis, &votes);
    }
    std::ranges::transform(votes, solid_.begin(), [](std::uint8_t count) { return static_cast<std::uint8_t>(count >= ENCLOSING ? 1 : 0); });
    hasInside_ = std::ranges::find(solid_, std::uint8_t{ 1 }) != solid_.end();
    for (const Corners& corners : placed) {
        cover(corners);
    }
}

/**
 **/
glm::dvec3 Cells::toGrid(const glm::vec3& point) const {
    return ((glm::dvec3(point) - middle_) / width_) + (glm::dvec3(size_) / 2.0);
}

/**
 **/
std::size_t Cells::count() const noexcept {
    return solid_.size();
}

/**
 **/
const glm::ivec3& Cells::strides() const noexcept {
    return strides_;
}

/**
 **/
bool Cells::hasInside() const noexcept {
    return hasInside_;
}

/**
 **/
glm::dvec3 Cells::centre(std::uint32_t cell) const {
    const int place = static_cast<int>(cell);
    return glm::dvec3(place % strides_.y, place % strides_.z / strides_.y, place / strides_.z) + 0.5;
}

/**
 **/
std::uint32_t Cells::at(const glm::dvec3& place) const {
    // compared before it is converted, since an int does not hold every double
    for (glm::length_t axis = 0; axis < AXES; axis++) {
        const bool held = place[axis] >= 0.0 && place[axis] < static_cast<double>(size_[axis]);
        if (!held) {
            return NONE;
        }
    }
    const std::uint32_t cell = cellOf(glm::ivec3(glm::floor(place)));
    return inMesh(cell) ? cell : NONE;
}

/**
 **/
bool Cells::clear(std::uint32_t cell, const glm::dvec3& place) const {
    return walk(centre(cell), place, [this](const glm::ivec3& passed) { return onGrid(passed) && inMesh(cellOf(passed)); });
}

/**
 **/
std::vector<std::uint32_t> Cells::along(const glm::dvec3& start, const glm::dvec3& end) const {
    // only the part of the line on the grid is followed, since the line can be of any length
    const glm::dvec3 way = end - start;
    double first = 0.0;
    double last = 1.0;
    for (glm::length_t axis = 0; axis < AXES; axis++) {
        const double side = size_[axis];
        if (way[axis] == 0.0) {
            if (start[axis] < 0.0 || start[axis] > side) {
                return {};
            }
            continue;
        }
        const auto [near, far] = std::minmax({ -start[axis] / way[axis], (side - start[axis]) / way[axis] });
        first = std::max(first, near);
        last = std::min(last, far);
    }
    std::vector<std::uint32_t> cells;
    if (first > last) {
        return cells;
    }
    walk(start + way * first, start + way * last, [this, &cells](const glm::ivec3& passed) {
        if (onGrid(passed) && inMesh(cellOf(passed))) {
            cells.push_back(cellOf(passed));
        }
        return true;
    });
    return cells;
}

/**
 **/
std::uint32_t Cells::cellOf(const glm::ivec3& cell) const {
    return static_cast<std::uint32_t>(cell.x + (cell.y * strides_.y) + (cell.z * strides_.z));
}

/**
 **/
bool Cells::onGrid(const glm::ivec3& cell) const {
    return cell.x >= 0 && cell.y >= 0 && cell.z >= 0 && cell.x < size_.x && cell.y < size_.y && cell.z < size_.z;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the low end, then the high end
std::array<int, 2> Cells::span(double low, double high, glm::length_t axis) const {
    const double last = size_[axis] - 2;
    const double first = std::clamp(std::floor(low), 1.0, last);
    const double end = std::clamp(std::floor(high), 1.0, last);
    return { static_cast<int>(first), static_cast<int>(end) };  // checked: both held within 1 and the last cell
}

/**
 **/
void Cells::cover(const Corners& corners) {
    const glm::dvec3 low = glm::min(corners[0], glm::min(corners[1], corners[2])) - REACH;
    const glm::dvec3 high = glm::max(corners[0], glm::max(corners[1], corners[2])) + REACH;
    const std::array<int, 2> across = span(low.x, high.x, 0);
    const std::array<int, 2> up = span(low.y, high.y, 1);
    const std::array<int, 2> deep = span(low.z, high.z, 2);
    for (int z = deep[0]; z <= deep[1]; z++) {
        for (int y = up[0]; y <= up[1]; y++) {
            for (int x = across[0]; x <= across[1]; x++) {
                std::uint8_t& solid = solid_[cellOf({ x, y, z })];
                const glm::dvec3 middle = glm::dvec3(x, y, z) + 0.5;
                if (solid == 0 && touches({ corners[0] - middle, corners[1] - middle, corners[2] - middle })) {
                    solid = 1;
                }
            }
        }
    }
}

/**
 **/
bool Cells::touches(const Corners& corners) {
    // two convex shapes are apart exactly when a side of one, or a direction square to an edge of
    // each, separates them. The cell's own sides are tested by the cells cover() goes through
    const auto apart = [&corners](const glm::dvec3& way) {
        const double half = (std::abs(way.x) + std::abs(way.y) + std::abs(way.z)) * (0.5 + REACH);
        const auto [least, most] = std::minmax({ glm::dot(corners[0], way), glm::dot(corners[1], way), glm::dot(corners[2], way) });
        return least > half || most < -half;
    };
    const std::array<glm::dvec3, 3> edges{ corners[1] - corners[0], corners[2] - corners[1], corners[0] - corners[2] };
    if (apart(glm::cross(edges[0], edges[1]))) {
        return false;
    }
    return std::ranges::none_of(edges, [&apart](const glm::dvec3& edge) {
        return apart({ 0.0, -edge.z, edge.y }) || apart({ edge.z, 0.0, -edge.x }) || apart({ -edge.y, edge.x, 0.0 });
    });
}

/**
 **/
void Cells::cross(const Corners& corners, glm::length_t axis, std::vector<Crossing>* crossings) const {
    const glm::length_t across = (axis + 1) % 3;
    const glm::length_t up = (axis + 2) % 3;
    const glm::dvec3 normal = glm::cross(corners[1] - corners[0], corners[2] - corners[0]);
    if (normal[axis] == 0.0) {
        return;
    }
    // A line through an edge that two triangles share passes through one of them alone. Each works
    // out where the edge is from its lower end, and an end at the line's height counts as above it
    const auto passes = [&](double u, double v) {
        bool in = false;
        for (std::size_t corner = 0; corner < corners.size(); corner++) {
            glm::dvec3 low = corners[corner];
            glm::dvec3 high = corners[(corner + 1) % corners.size()];
            if ((low[up] >= v) == (high[up] >= v)) {
                continue;
            }
            if (low[up] > high[up]) {
                std::swap(low, high);
            }
            if (u < low[across] + ((v - low[up]) * (high[across] - low[across]) / (high[up] - low[up]))) {
                in = !in;
            }
        }
        return in;
    };
    const glm::dvec3 low = glm::min(corners[0], glm::min(corners[1], corners[2]));
    const glm::dvec3 high = glm::max(corners[0], glm::max(corners[1], corners[2]));
    const std::array<int, 2> columns = span(low[across], high[across], across);
    const std::array<int, 2> rows = span(low[up], high[up], up);
    for (int row = rows[0]; row <= rows[1]; row++) {
        for (int column = columns[0]; column <= columns[1]; column++) {
            const double u = column + 0.5;
            const double v = row + 0.5;
            if (!passes(u, v)) {
                continue;
            }
            const double depth = corners[0][axis] - ((((u - corners[0][across]) * normal[across]) + ((v - corners[0][up]) * normal[up])) / normal[axis]);
            crossings->push_back({ .line = static_cast<std::uint32_t>((column * strides_[across]) + (row * strides_[up])), .way = normal[axis] > 0.0 ? 1 : -1,
                // a triangle seen nearly edge on would put it anywhere along the line
                .depth = std::clamp(depth, low[axis], high[axis]) });
        }
    }
}

/**
 **/
void Cells::enclose(std::vector<Crossing>* crossings, glm::length_t axis, std::vector<std::uint8_t>* votes) const {
    std::ranges::sort(*crossings, [](const Crossing& left, const Crossing& right) {
        return std::tie(left.line, left.depth, left.way) < std::tie(right.line, right.depth, right.way);
    });
    for (auto first = crossings->begin(); first != crossings->end();) {
        int beyond = 0;
        auto last = first;
        for (; last != crossings->end() && last->line == first->line; ++last) {
            beyond += last->way;
        }
        int passed = 0;
        std::uint32_t cell = first->line;
        for (int step = 0; step < size_[axis]; step++) {
            for (; first != last && first->depth < step + 0.5; ++first) {
                passed += first->way;
                beyond -= first->way;
            }
            if (passed != 0 && beyond != 0) {
                (*votes)[cell]++;
            }
            cell += static_cast<std::uint32_t>(strides_[axis]);
        }
        first = last;
    }
}

/**
 **/
template <typename Visit>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - from one place, to the other
bool Cells::walk(const glm::dvec3& from, const glm::dvec3& to, const Visit& visit) {
    // arrays, since indexing a vector here takes most of the time of a search
    std::array<int, 3> cell{};
    std::array<int, 3> step{};
    // how much of the line there is before it leaves the cell along each axis, and between sides
    std::array<double, 3> leaves{};
    std::array<double, 3> between{};
    for (std::size_t axis = 0; axis < cell.size(); axis++) {
        const double start = from[static_cast<glm::length_t>(axis)];
        const double way = to[static_cast<glm::length_t>(axis)] - start;
        const double low = std::floor(start);
        cell[axis] = static_cast<int>(low);
        leaves[axis] = std::numeric_limits<double>::max();
        if (way != 0.0) {
            step[axis] = way > 0.0 ? 1 : -1;
            between[axis] = 1.0 / std::abs(way);
            leaves[axis] = (way > 0.0 ? low + 1.0 - start : start - low) * between[axis];
        }
    }
    while (visit(glm::ivec3(cell[0], cell[1], cell[2]))) {
        const double next = std::min(leaves[0], std::min(leaves[1], leaves[2]));
        if (next >= 1.0 - TIE) {
            return true;
        }
        for (std::size_t axis = 0; axis < cell.size(); axis++) {
            if (leaves[axis] <= next + TIE) {
                cell[axis] += step[axis];
                leaves[axis] += between[axis];
            }
        }
    }
    return false;
}

};  // namespace v3d::brep::weight::internal
