/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lattice.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::brep::flat::internal {

namespace {

/** The most points a lattice may have, over the whole box round the area. **/
constexpr double MOST_POINTS = 1 << 18;

/** The fewest steps between two floats, at the largest coordinate, that a spacing may be. **/
constexpr double FEWEST_STEPS = 16.0;

/** Half of a length. **/
constexpr double HALF = 0.5;

/** The point of a line nearest to a place. **/
glm::dvec2 nearest(const glm::dvec2& from, const glm::dvec2& to, const glm::dvec2& place) {
    const glm::dvec2 along = to - from;
    const double squared = glm::dot(along, along);
    if (squared <= 0.0) {
        return from;
    }
    return from + (along * glm::clamp(glm::dot(place - from, along) / squared, 0.0, 1.0));
}

/**
 * The last of a run of places a step apart that is not past a place, or the first of them.
 * @param offset how far the place is beyond the first, at most the length of the run
 **/
std::int64_t lastBefore(double offset, double step) {
    return static_cast<std::int64_t>(std::max(0.0, std::floor(offset / step)));  // checked: from 0 to MOST_POINTS
}

};  // namespace

/**
 **/
Lattice::Lattice(std::span<const glm::vec2> points, float spacing) :
    spacing_(spacing),
    rowHeight_(spacing_ * std::numbers::sqrt3 * HALF) {
    glm::dvec2 low(points.front());
    glm::dvec2 high(low);
    for (const glm::vec2& point : points) {
        low = glm::min(low, glm::dvec2(point));
        high = glm::max(high, glm::dvec2(point));
    }
    middle_ = (low + high) * HALF;
    const glm::dvec2 reach = (high - low) * HALF;
    const double rowsUp = std::floor(reach.y / rowHeight_);
    const double columnsAcross = std::floor(reach.x / spacing_) + 1.0;
    const double count = ((2.0 * rowsUp) + 1.0) * ((2.0 * columnsAcross) + 1.0);
    const glm::dvec2 largest = glm::max(glm::abs(low), glm::abs(high));
    const double step = std::max(largest.x, largest.y) * std::numeric_limits<float>::epsilon();
    usable_ = count <= MOST_POINTS && spacing_ >= step * FEWEST_STEPS;
    if (!usable_) {
        return;
    }
    middleRow_ = static_cast<std::int64_t>(rowsUp);
    middleColumn_ = static_cast<std::int64_t>(columnsAcross);
    rows_ = (2 * middleRow_) + 1;
    columns_ = (2 * middleColumn_) + 1;
    left_.resize(static_cast<std::size_t>(rows_ * columns_), 0);
    sides_.resize(static_cast<std::size_t>(rows_));
}

/**
 **/
bool Lattice::usable() const noexcept {
    return usable_;
}

/**
 **/
void Lattice::addSide(const glm::dvec2& from, const glm::dvec2& to) {
    clear(from, to);
    // a side holds its lower end and not its upper one, so a row through a corner crosses the two
    // sides that meet there once, or twice at a tip
    const glm::dvec2& low = from.y < to.y ? from : to;
    const glm::dvec2& high = from.y < to.y ? to : from;
    const double origin = rowStart(0).y;
    for (std::int64_t row = lastBefore(low.y - origin, rowHeight_); row < rows_; ++row) {
        const double y = rowStart(row).y;
        if (y >= high.y) {
            break;
        }
        if (y >= low.y) {
            sides_[static_cast<std::size_t>(row)].push_back(low.x + ((y - low.y) * (high.x - low.x) / (high.y - low.y)));
        }
    }
}

/**
 **/
void Lattice::clear(const glm::dvec2& from, const glm::dvec2& to) {
    const double reach = spacing_ * HALF;
    const glm::dvec2 low = glm::min(from, to) - reach;
    const glm::dvec2 high = glm::max(from, to) + reach;
    const double origin = rowStart(0).y;
    for (std::int64_t row = lastBefore(low.y - origin, rowHeight_); row < rows_; ++row) {
        const glm::dvec2 start = rowStart(row);
        if (start.y > high.y) {
            break;
        }
        for (std::int64_t column = lastBefore(low.x - start.x, spacing_); column < columns_; ++column) {
            const glm::dvec2 place(start.x + (static_cast<double>(column) * spacing_), start.y);
            if (place.x > high.x) {
                break;
            }
            if (glm::distance(nearest(from, to, place), place) < reach) {
                left_[static_cast<std::size_t>((row * columns_) + column)] = 1;
            }
        }
    }
}

/**
 **/
std::vector<glm::vec2> Lattice::inside() {
    std::vector<glm::vec2> found;
    for (std::int64_t row = 0; row < rows_; ++row) {
        std::vector<double>& sides = sides_[static_cast<std::size_t>(row)];
        std::ranges::sort(sides);
        const glm::dvec2 start = rowStart(row);
        std::size_t passed = 0;
        for (std::int64_t column = 0; column < columns_; ++column) {
            const double x = start.x + (static_cast<double>(column) * spacing_);
            while (passed < sides.size() && sides[passed] < x) {
                ++passed;
            }
            if (passed % 2 == 1 && left_[static_cast<std::size_t>((row * columns_) + column)] == 0) {
                found.emplace_back(glm::dvec2(x, start.y));
            }
        }
    }
    return found;
}

/**
 **/
glm::dvec2 Lattice::rowStart(std::int64_t row) const {
    const std::int64_t fromMiddle = row - middleRow_;
    const double shift = fromMiddle % 2 == 0 ? 0.0 : HALF;
    return middle_ + glm::dvec2((shift - static_cast<double>(middleColumn_)) * spacing_, static_cast<double>(fromMiddle) * rowHeight_);
}

};  // namespace v3d::brep::flat::internal
