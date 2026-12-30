/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Grid.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/common.hpp>

#include "Point.h"
#include "Segment.h"

namespace v3d::image::outline::internal {

/**
 **/
Grid::Grid(const Point& extent) :
    columns_((extent.x / SIDE) + 1),
    squares_(static_cast<std::size_t>(columns_ * ((extent.y / SIDE) + 1))) {
}

/**
 **/
std::size_t Grid::index(const Point& square) const {
    return static_cast<std::size_t>((square.y * columns_) + square.x);
}

/**
 **/
void Grid::add(const Edge& edge, const Segment& line) {
    const Segment down = line.from.y <= line.to.y ? line : Segment{line.to, line.from};
    const Point along = down.to - down.from;
    const std::int64_t least = std::min(down.from.x, down.to.x);
    const std::int64_t greatest = std::max(down.from.x, down.to.x);
    for (std::int64_t row = down.from.y / SIDE; row <= down.to.y / SIDE; ++row) {
        std::int64_t left = least;
        std::int64_t right = greatest;
        if (along.y != 0) {
            // where the line enters and leaves this row of squares. The division drops a
            // fraction, so the range is widened by a step at each end
            const std::int64_t top = std::max(row * SIDE, down.from.y) - down.from.y;
            const std::int64_t bottom = std::min((row + 1) * SIDE, down.to.y) - down.from.y;
            const std::int64_t enters = down.from.x + ((top * along.x) / along.y);
            const std::int64_t leaves = down.from.x + ((bottom * along.x) / along.y);
            left = std::max(least, std::min(enters, leaves) - 1);
            right = std::min(greatest, std::max(enters, leaves) + 1);
        }
        for (std::int64_t column = left / SIDE; column <= right / SIDE; ++column) {
            squares_[index({column, row})].push_back(edge);
        }
    }
}

/**
 **/
std::vector<Grid::Edge> Grid::around(const Segment& diagonal) const {
    std::vector<Edge> found;
    const Point least = glm::min(diagonal.from, diagonal.to) / SIDE;
    const Point greatest = glm::max(diagonal.from, diagonal.to) / SIDE;
    for (std::int64_t row = least.y; row <= greatest.y; ++row) {
        for (std::int64_t column = least.x; column <= greatest.x; ++column) {
            const std::vector<Edge>& edges = squares_[index({column, row})];
            found.insert(found.end(), edges.begin(), edges.end());
        }
    }
    return found;
}

};  // namespace v3d::image::outline::internal
