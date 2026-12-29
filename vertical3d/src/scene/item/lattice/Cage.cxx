/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cage.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::lattice {

namespace {

constexpr std::string_view PREFIX = "point.";
constexpr std::string_view AXES = "xyz";

/**
 * The points along one axis that move a place, each with how much of its offset the place takes.
 * The amounts add up to 1.
 **/
using Shares = std::array<std::pair<int, double>, 4>;

/**
 * The uniform cubic B-spline, which blends the four points round a place. Each row is one point's
 * share of the place, in sixths, as the factors of 1, t, t squared and t cubed. t is how far the
 * place is from the second point to the third.
 **/
constexpr std::array<std::array<double, 4>, 4> SPLINE = { { { 1.0, -3.0, 3.0, -1.0 }, { 4.0, 0.0, -6.0, 3.0 }, { 1.0, 3.0, 3.0, -3.0 }, { 0.0, 0.0, 0.0, 1.0 } } };
constexpr double SIXTHS = 6.0;

/**
 * @param along how far along the axis the place is, from 0 at the least side of the box to 1 at the
 *        greatest
 * @param count how many points there are along the axis
 **/
Shares sharesOf(double along, int count, Interpolation interpolation) {
    const double steps = along * (count - 1);
    const int first = std::clamp(static_cast<int>(std::floor(steps)), 0, count - 2);     // checked: a place in the box is finite, and so is the count
    const double t = steps - first;
    if (interpolation == Interpolation::Trilinear) {
        return { std::pair(first, 1.0 - t), std::pair(first + 1, t), std::pair(0, 0.0), std::pair(0, 0.0) };
    }
    const auto shareOf = [t](const std::array<double, 4>& row) { return ((((((row[3] * t) + row[2]) * t) + row[1]) * t) + row[0]) / SIXTHS; };
    // the point at a side stands in for those past it
    return { std::pair(std::max(first - 1, 0), shareOf(SPLINE[0])), std::pair(first, shareOf(SPLINE[1])),
        std::pair(first + 1, shareOf(SPLINE[2])), std::pair(std::min(first + 2, count - 1), shareOf(SPLINE[3])) };
}

};  // namespace

/**
 **/
std::string_view name(Interpolation interpolation) noexcept {
    return interpolation == Interpolation::Trilinear ? "trilinear" : "bspline";
}

/**
 **/
std::optional<Interpolation> interpolationNamed(std::string_view text) noexcept {
    for (const Interpolation each : INTERPOLATIONS) {
        if (name(each) == text) {
            return each;
        }
    }
    return std::nullopt;
}

/**
 **/
Cage::Cage(const Counts& counts, Interpolation interpolation) :
    counts_(counts),
    interpolation_(interpolation),
    offsets_(static_cast<std::size_t>(counts[0]) * static_cast<std::size_t>(counts[1]) * static_cast<std::size_t>(counts[2]), glm::vec3(0.0F)) {
}

/**
 **/
bool Cage::valid(const Counts& counts) noexcept {
    return std::ranges::all_of(counts, [](int count) { return count >= LEAST && count <= MOST; });
}

/**
 **/
bool Cage::valid() const noexcept {
    return std::ranges::all_of(offsets_, [](const glm::vec3& offset) {
        return std::isfinite(offset.x) && std::isfinite(offset.y) && std::isfinite(offset.z);
    });
}

/**
 **/
const Counts& Cage::counts() const noexcept {
    return counts_;
}

/**
 **/
Interpolation Cage::interpolation() const noexcept {
    return interpolation_;
}

/**
 **/
void Cage::interpolation(Interpolation interpolation) noexcept {
    interpolation_ = interpolation;
}

/**
 **/
std::size_t Cage::size() const noexcept {
    return offsets_.size();
}

/**
 **/
const glm::vec3& Cage::offset(std::size_t point) const {
    return offsets_[point];
}

/**
 **/
void Cage::offset(std::size_t point, const glm::vec3& offset) {
    offsets_[point] = offset;
}

/**
 **/
glm::vec3 Cage::rest(std::size_t point) const {
    glm::vec3 found(0.0F);
    auto left = static_cast<int>(point);
    for (int axis = 0; axis < 3; axis++) {
        const int count = counts_[static_cast<std::size_t>(axis)];
        found[axis] = (static_cast<float>(left % count) / static_cast<float>(count - 1)) - 0.5F;
        left /= count;
    }
    return found;
}

/**
 **/
glm::vec3 Cage::position(std::size_t point) const {
    return rest(point) + offsets_[point];
}

/**
 **/
std::size_t Cage::at(const Counts& place) const noexcept {
    const auto wide = static_cast<std::size_t>(counts_[0]);
    const auto high = static_cast<std::size_t>(counts_[1]);
    return static_cast<std::size_t>(place[0]) + (wide * (static_cast<std::size_t>(place[1]) + (high * static_cast<std::size_t>(place[2]))));
}

/**
 **/
bool Cage::resting() const noexcept {
    return std::ranges::all_of(offsets_, [](const glm::vec3& offset) { return offset == glm::vec3(0.0F); });
}

/**
 **/
glm::dvec3 Cage::displacement(const glm::dvec3& place) const {
    std::array<Shares, 3> shares;
    for (int axis = 0; axis < 3; axis++) {
        const auto each = static_cast<std::size_t>(axis);
        shares[each] = sharesOf(std::clamp(place[axis] + 0.5, 0.0, 1.0), counts_[each], interpolation_);
    }
    glm::dvec3 sum(0.0);
    for (const auto& [z, deep] : shares[2]) {
        for (const auto& [y, high] : shares[1]) {
            for (const auto& [x, wide] : shares[0]) {
                sum += deep * high * wide * glm::dvec3(offsets_[at({ x, y, z })]);
            }
        }
    }
    return sum;
}

/**
 **/
Cage Cage::resized(const Counts& counts) const {
    Cage made(counts, interpolation_);
    for (std::size_t point = 0; point < made.size(); point++) {
        made.offsets_[point] = glm::vec3(displacement(glm::dvec3(made.rest(point))));
    }
    return made;
}

/**
 **/
std::string Cage::path(const Part& part) {
    return std::string(PREFIX) + std::to_string(part.point) + "." + AXES[static_cast<std::size_t>(part.axis)];
}

/**
 **/
std::optional<Cage::Part> Cage::partAt(std::string_view path) noexcept {
    if (!path.starts_with(PREFIX)) {
        return std::nullopt;
    }
    const std::string_view rest = path.substr(PREFIX.size());
    Part part;
    const auto [end, error] = std::from_chars(rest.data(), rest.data() + rest.size(), part.point);
    const std::string_view after = rest.substr(static_cast<std::size_t>(end - rest.data()));
    // one number has one path, so a leading zero names none
    const bool padded = rest.size() > 1 && rest.front() == '0' && rest[1] != '.';
    if (error != std::errc() || padded || after.size() != 2 || after.front() != '.' || !AXES.contains(after.back())) {
        return std::nullopt;
    }
    part.axis = static_cast<int>(AXES.find(after.back()));
    return part;
}

};  // namespace v3d::editor::scene::item::lattice
