/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mask.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::image::outline::internal {

namespace {

/** The side of the square of cells made of a cell and its neighbours. **/
constexpr std::size_t BLOCK = 3;

/**
 * How many cells to each side a cell's value spreads, by how many rows away it is. The distance
 * between two cells is that of their nearest points, so touching cells are at a distance of 0.
 **/
std::vector<int> reaches(std::int64_t pixels) {
    std::vector<int> reach;
    std::int64_t across = pixels;
    for (std::int64_t row = 0; row <= pixels; ++row) {
        const std::int64_t down = std::max<std::int64_t>(row - 1, 0);
        while (((across - 1) * (across - 1)) + (down * down) >= pixels * pixels) {
            --across;
        }
        reach.push_back(static_cast<int>(across));
    }
    return reach;
}

};  // namespace

/**
 **/
Mask::Mask(const glm::ivec2& size) :
    size_(size),
    cells_(size + 2),
    painted_(static_cast<std::size_t>(cells_.x) * static_cast<std::size_t>(cells_.y), 0) {
}

/**
 **/
const glm::ivec2& Mask::size() const {
    return size_;
}

/**
 **/
std::size_t Mask::index(const glm::ivec2& pixel) const {
    return (static_cast<std::size_t>(pixel.y + 1) * static_cast<std::size_t>(cells_.x)) + static_cast<std::size_t>(pixel.x + 1);
}

/**
 **/
bool Mask::at(const glm::ivec2& pixel) const {
    return painted_[index(pixel)] != 0;
}

/**
 **/
void Mask::paint(const glm::ivec2& pixel) {
    painted_[index(pixel)] = 1;
}

/**
 **/
void Mask::paintAll() {
    std::ranges::fill(painted_, std::uint8_t{1});
    clearBorder();
}

/**
 **/
void Mask::clearBorder() {
    const auto across = static_cast<std::size_t>(cells_.x);
    std::fill_n(painted_.begin(), cells_.x, std::uint8_t{0});
    std::fill_n(painted_.end() - cells_.x, cells_.x, std::uint8_t{0});
    for (std::size_t row = 0; row < painted_.size(); row += across) {
        painted_[row] = 0;
        painted_[row + across - 1] = 0;
    }
}

/**
 **/
void Mask::dropIslands(std::size_t fewest) {
    const auto across = static_cast<std::size_t>(cells_.x);
    std::vector<std::uint8_t> seen(painted_.size(), 0);
    std::vector<std::size_t> island;
    for (std::size_t start = 0; start < painted_.size(); ++start) {
        if (painted_[start] == 0 || seen[start] != 0) {
            continue;
        }
        island.assign(1, start);
        seen[start] = 1;
        for (std::size_t next = 0; next < island.size(); ++next) {
            // a painted cell is never on the border, so it has all eight neighbours
            const std::size_t corner = island[next] - across - 1;
            for (std::size_t i = 0; i < BLOCK * BLOCK; ++i) {
                const std::size_t beside = corner + ((i / BLOCK) * across) + (i % BLOCK);
                if (painted_[beside] != 0 && seen[beside] == 0) {
                    seen[beside] = 1;
                    island.push_back(beside);
                }
            }
        }
        if (island.size() < fewest) {
            for (const std::size_t cell : island) {
                painted_[cell] = 0;
            }
        }
    }
}

/**
 **/
void Mask::grow(std::int64_t pixels) {
    spread(pixels);
    clearBorder();
}

/**
 **/
void Mask::shrink(std::int64_t pixels) {
    invert();
    spread(pixels);
    invert();
}

/**
 **/
void Mask::invert() {
    std::ranges::transform(painted_, painted_.begin(), [](std::uint8_t cell) { return static_cast<std::uint8_t>(cell == 0 ? 1 : 0); });
}

/**
 **/
int Mask::nextPainted(const glm::ivec2& cell) const {
    int row = cell.y;
    while (row < cells_.y && !at({cell.x - 1, row - 1})) {
        ++row;
    }
    return row;
}

/**
 **/
void Mask::spread(std::int64_t pixels) {
    // twice the longest side of the mask reaches every cell from any other
    const std::int64_t distance = std::min<std::int64_t>(pixels, std::int64_t{2} * std::max(cells_.x, cells_.y));
    if (distance <= 0) {
        return;
    }
    const std::vector<int> reach = reaches(distance);
    const auto across = static_cast<std::size_t>(cells_.x);
    std::vector<std::uint8_t> grown;
    grown.reserve(painted_.size());
    // the nearest rows at or above this one, and at or below it, whose cell in each column is
    // painted. A column with none above has a row further off than the distance
    std::vector<std::int64_t> above(across, -distance - 1);
    std::vector<int> below(across, -1);
    // how many more painted cells reach each cell of the row than reach the one before it
    std::vector<int> changes(across + 1, 0);
    for (int y = 0; y < cells_.y; ++y) {
        std::ranges::fill(changes, 0);
        for (std::size_t x = 0; x < across; ++x) {
            if (below[x] < y) {
                below[x] = nextPainted({static_cast<int>(x), y});
            }
            if (below[x] == y) {
                above[x] = y;
            }
            const std::int64_t down = below[x] < cells_.y ? below[x] - y : distance + 1;
            const std::int64_t rows = std::min(y - above[x], down);
            if (rows <= distance) {
                const auto sideways = static_cast<std::size_t>(reach[static_cast<std::size_t>(rows)]);
                ++changes[x - std::min(x, sideways)];
                --changes[std::min(x + sideways, across - 1) + 1];
            }
        }
        int covered = 0;
        for (std::size_t x = 0; x < across; ++x) {
            covered += changes[x];
            grown.push_back(covered > 0 ? 1 : 0);
        }
    }
    painted_ = std::move(grown);
}

/**
 **/
void Mask::fillHoles() {
    const auto across = static_cast<std::size_t>(cells_.x);
    std::vector<std::uint8_t> outside(painted_.size(), 0);
    std::vector<std::size_t> pending{0};
    outside[0] = 1;
    const auto visit = [this, &outside, &pending](std::size_t cell) {
        if (painted_[cell] == 0 && outside[cell] == 0) {
            outside[cell] = 1;
            pending.push_back(cell);
        }
    };
    while (!pending.empty()) {
        const std::size_t cell = pending.back();
        pending.pop_back();
        // the cell before the first of a row is the last of the row above. Both are on the border,
        // which is all outside
        if (cell >= 1) {
            visit(cell - 1);
        }
        if (cell + 1 < painted_.size()) {
            visit(cell + 1);
        }
        if (cell >= across) {
            visit(cell - across);
        }
        if (cell + across < painted_.size()) {
            visit(cell + across);
        }
    }
    painted_ = std::move(outside);
    invert();
}

};  // namespace v3d::image::outline::internal
