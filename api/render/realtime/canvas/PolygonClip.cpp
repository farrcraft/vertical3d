/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PolygonClip.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::render::realtime::canvas {

namespace {

/**
 * @return twice the signed area of the triangle through three points: above 0 when it turns
 *         counter clockwise
 **/
float turn(const glm::vec2& first, const glm::vec2& second, const glm::vec2& third) {
    return ((second.x - first.x) * (third.y - first.y)) - ((second.y - first.y) * (third.x - first.x));
}

/**
 * @return twice the signed area of a polygon
 **/
float area(std::span<const glm::vec2> polygon) {
    float sum = 0.0F;
    for (std::size_t corner = 0; corner < polygon.size(); corner++) {
        const glm::vec2& from = polygon[corner];
        const glm::vec2& to = polygon[(corner + 1) % polygon.size()];
        sum += (from.x * to.y) - (to.x * from.y);
    }
    return sum;
}

/**
 * @return whether a point lies on a segment, given that the three are in line
 **/
bool within(const glm::vec2& from, const glm::vec2& to, const glm::vec2& point) {
    return point.x >= std::min(from.x, to.x) && point.x <= std::max(from.x, to.x) && point.y >= std::min(from.y, to.y) &&
        point.y <= std::max(from.y, to.y);
}

/**
 * @return whether two segments share any point, ends included
 **/
bool meet(const glm::vec2& start, const glm::vec2& end, const glm::vec2& otherStart, const glm::vec2& otherEnd) {
    // which side of each segment the other's ends lie on
    const float toStart = turn(start, end, otherStart);
    const float toEnd = turn(start, end, otherEnd);
    const float fromStart = turn(otherStart, otherEnd, start);
    const float fromEnd = turn(otherStart, otherEnd, end);
    const auto apart = [](float one, float two) {
        return (one > 0.0F && two < 0.0F) || (one < 0.0F && two > 0.0F);
    };
    if (apart(toStart, toEnd) && apart(fromStart, fromEnd)) {
        return true;
    }
    return (toStart == 0.0F && within(start, end, otherStart)) || (toEnd == 0.0F && within(start, end, otherEnd)) ||
        (fromStart == 0.0F && within(otherStart, otherEnd, start)) || (fromEnd == 0.0F && within(otherStart, otherEnd, end));
}

/**
 * @return whether any two edges of a polygon meet other than where neighbours share a corner
 **/
bool crosses(std::span<const glm::vec2> polygon) {
    const std::size_t count = polygon.size();
    for (std::size_t first = 0; first < count; first++) {
        for (std::size_t second = first + 1; second < count; second++) {
            const bool neighbours = second == first + 1 || (first == 0 && second == count - 1);
            if (neighbours) {
                continue;
            }
            if (meet(polygon[first], polygon[(first + 1) % count], polygon[second], polygon[(second + 1) % count])) {
                return true;
            }
        }
    }
    return false;
}

/**
 * @return whether a point lies inside a counter clockwise triangle or on its edge
 **/
bool inside(const std::array<glm::vec2, 3>& triangle, const glm::vec2& point) {
    return turn(triangle[0], triangle[1], point) >= 0.0F && turn(triangle[1], triangle[2], point) >= 0.0F &&
        turn(triangle[2], triangle[0], point) >= 0.0F;
}

/**
 * Cut a counter clockwise polygon that does not cross itself into triangles, by clipping ears.
 *
 * @return the triangles as corners of the polygon, or nothing when no ear can be found
 **/
std::vector<std::vector<std::size_t>> ears(std::span<const glm::vec2> polygon) {
    std::vector<std::size_t> left(polygon.size());
    for (std::size_t corner = 0; corner < left.size(); corner++) {
        left[corner] = corner;
    }
    std::vector<std::vector<std::size_t>> triangles;
    while (left.size() > 3) {
        bool found = false;
        for (std::size_t corner = 0; corner < left.size() && !found; corner++) {
            const std::size_t previous = left[(corner + left.size() - 1) % left.size()];
            const std::size_t current = left[corner];
            const std::size_t next = left[(corner + 1) % left.size()];
            if (turn(polygon[previous], polygon[current], polygon[next]) <= 0.0F) {
                continue;
            }
            const auto blocks = [&](std::size_t other) {
                return other != previous && other != current && other != next &&
                    inside({polygon[previous], polygon[current], polygon[next]}, polygon[other]);
            };
            if (std::ranges::any_of(left, blocks)) {
                continue;
            }
            triangles.push_back({previous, current, next});
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(corner));
            found = true;
        }
        if (!found) {
            return {};
        }
    }
    triangles.push_back(left);
    return triangles;
}

/**
 * @return whether a counter clockwise polygon, as corners of another, turns left or not at all at
 *         every corner
 **/
bool convex(std::span<const glm::vec2> polygon, const std::vector<std::size_t>& piece) {
    for (std::size_t corner = 0; corner < piece.size(); corner++) {
        const glm::vec2& previous = polygon[piece[(corner + piece.size() - 1) % piece.size()]];
        const glm::vec2& next = polygon[piece[(corner + 1) % piece.size()]];
        if (turn(previous, polygon[piece[corner]], next) < 0.0F) {
            return false;
        }
    }
    return true;
}

/**
 * Join two counter clockwise pieces across an edge they share, if the result stays convex.
 *
 * @return the joined piece, or nothing when they share no edge or the join is not convex
 **/
std::vector<std::size_t> join(std::span<const glm::vec2> polygon, const std::vector<std::size_t>& first, const std::vector<std::size_t>& second) {
    for (std::size_t edge = 0; edge < first.size(); edge++) {
        const std::size_t from = first[edge];
        const std::size_t to = first[(edge + 1) % first.size()];
        // the second piece runs the shared edge the other way
        const auto back = std::ranges::find(second, to);
        if (back == second.end()) {
            continue;
        }
        const std::size_t at = static_cast<std::size_t>(back - second.begin());
        if (second[(at + 1) % second.size()] != from) {
            continue;
        }
        // the first piece up to the edge, then the second piece round from the edge's far end
        std::vector<std::size_t> joined(first.begin(), first.begin() + static_cast<std::ptrdiff_t>(edge) + 1);
        for (std::size_t step = 1; step + 1 < second.size(); step++) {
            joined.push_back(second[(at + 1 + step) % second.size()]);
        }
        joined.insert(joined.end(), first.begin() + static_cast<std::ptrdiff_t>(edge) + 1, first.end());
        if (convex(polygon, joined)) {
            return joined;
        }
        return {};
    }
    return {};
}

/**
 * Merge triangles into convex pieces, joining any two across a shared edge while the join stays
 * convex.
 **/
std::vector<std::vector<std::size_t>> merge(std::span<const glm::vec2> polygon, std::vector<std::vector<std::size_t>> pieces) {
    bool joined = true;
    while (joined) {
        joined = false;
        for (std::size_t first = 0; first < pieces.size() && !joined; first++) {
            for (std::size_t second = first + 1; second < pieces.size() && !joined; second++) {
                std::vector<std::size_t> whole = join(polygon, pieces[first], pieces[second]);
                if (whole.empty()) {
                    continue;
                }
                pieces[first] = std::move(whole);
                pieces.erase(pieces.begin() + static_cast<std::ptrdiff_t>(second));
                joined = true;
            }
        }
    }
    return pieces;
}

};  // namespace

/**
 **/
std::vector<PolygonClip::Cutting> PolygonClip::side(const std::vector<Cutting>& polygon, const glm::vec2& from, const glm::vec2& to, bool left) {
    std::vector<Cutting> kept;
    // a polygon that only touches the line keeps nothing, rather than a sliver with no area
    bool reaches = false;
    for (std::size_t corner = 0; corner < polygon.size(); corner++) {
        const Cutting& current = polygon[corner];
        const Cutting& next = polygon[(corner + 1) % polygon.size()];
        const float sign = left ? 1.0F : -1.0F;
        const float here = turn(from, to, current.at) * sign;
        const float there = turn(from, to, next.at) * sign;
        if (here >= 0.0F) {
            kept.push_back(current);
            reaches = reaches || here > 0.0F;
        }
        if ((here > 0.0F && there < 0.0F) || (here < 0.0F && there > 0.0F)) {
            const float along = here / (here - there);
            kept.push_back(Cutting{.at = glm::mix(current.at, next.at, along), .weights = glm::mix(current.weights, next.weights, along)});
        }
    }
    if (!reaches || kept.size() < 3) {
        kept.clear();
    }
    return kept;
}

/**
 **/
std::vector<PolygonClip::Weights> PolygonClip::weights(const std::vector<Cutting>& polygon) {
    std::vector<PolygonClip::Weights> result;
    result.reserve(polygon.size());
    for (const Cutting& corner : polygon) {
        result.push_back(corner.weights);
    }
    return result;
}

/**
 **/
bool PolygonClip::set(std::span<const glm::vec2> polygon, Keep keep) {
    pieces_.clear();
    if (polygon.size() < 3 || area(polygon) == 0.0F || crosses(polygon)) {
        return false;
    }
    std::vector<glm::vec2> around(polygon.begin(), polygon.end());
    if (area(around) < 0.0F) {
        std::ranges::reverse(around);
    }
    const std::vector<std::vector<std::size_t>> triangles = ears(around);
    if (triangles.empty()) {
        return false;
    }
    for (const std::vector<std::size_t>& piece : merge(around, triangles)) {
        std::vector<glm::vec2> corners;
        corners.reserve(piece.size());
        for (const std::size_t corner : piece) {
            corners.push_back(around[corner]);
        }
        pieces_.push_back(std::move(corners));
    }
    keep_ = keep;
    return true;
}

/**
 **/
void PolygonClip::reset() noexcept {
    pieces_.clear();
}

/**
 **/
bool PolygonClip::active() const noexcept {
    return !pieces_.empty();
}

/**
 **/
const std::vector<std::vector<glm::vec2>>& PolygonClip::pieces() const noexcept {
    return pieces_;
}

/**
 **/
void PolygonClip::cut(const std::array<glm::vec2, 3>& triangle, std::vector<std::vector<Weights>>* kept) const {
    kept->clear();
    const std::vector<Cutting> whole{
        {.at = triangle[0], .weights = Weights(1.0F, 0.0F, 0.0F)},
        {.at = triangle[1], .weights = Weights(0.0F, 1.0F, 0.0F)},
        {.at = triangle[2], .weights = Weights(0.0F, 0.0F, 1.0F)}};

    if (keep_ == Keep::Inside) {
        for (const std::vector<glm::vec2>& piece : pieces_) {
            std::vector<Cutting> part = whole;
            for (std::size_t edge = 0; edge < piece.size() && !part.empty(); edge++) {
                part = side(part, piece[edge], piece[(edge + 1) % piece.size()], true);
            }
            if (!part.empty()) {
                kept->push_back(weights(part));
            }
        }
        return;
    }

    // what is outside every piece: each piece takes its inside away from every fragment left,
    // leaving one fragment for each of its edges the fragment reaches past
    std::vector<std::vector<Cutting>> fragments{whole};
    for (const std::vector<glm::vec2>& piece : pieces_) {
        std::vector<std::vector<Cutting>> outside;
        for (const std::vector<Cutting>& fragment : fragments) {
            std::vector<Cutting> rest = fragment;
            for (std::size_t edge = 0; edge < piece.size() && !rest.empty(); edge++) {
                const glm::vec2& from = piece[edge];
                const glm::vec2& to = piece[(edge + 1) % piece.size()];
                std::vector<Cutting> beyond = side(rest, from, to, false);
                if (!beyond.empty()) {
                    outside.push_back(std::move(beyond));
                }
                rest = side(rest, from, to, true);
            }
        }
        fragments = std::move(outside);
    }
    for (const std::vector<Cutting>& fragment : fragments) {
        kept->push_back(weights(fragment));
    }
}

};  // namespace v3d::render::realtime::canvas
