/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Simplifier.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <tuple>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "Grid.h"
#include "Loop.h"
#include "Point.h"
#include "Segment.h"
#include "Triangle.h"

namespace v3d::image::outline::internal {

namespace {

/** An outline has at least this many points. **/
constexpr std::size_t FEWEST = 3;

/** A line whose room to the tolerance is less than this somewhere, in steps, is refused. **/
constexpr double LEAST_ROOM = 0.5;

/** How far a point is from a line. **/
double away(const glm::dvec2& point, const Segment& line) {
    const glm::dvec2 from(line.from);
    const glm::dvec2 along = glm::dvec2(line.to) - from;
    const double part = std::clamp(glm::dot(point - from, along) / glm::dot(along, along), 0.0, 1.0);
    return glm::distance(point, from + (along * part));
}

};  // namespace

/**
 **/
bool Simplifier::Change::operator>(const Change& other) const {
    return std::tie(area, first, second) > std::tie(other.area, other.first, other.second);
}

/**
 **/
Simplifier::Simplifier(const std::vector<Loop>& loops, const glm::ivec2& size, float tolerance) :
    loops_(loops),
    extent_(Point(size) * UNITS_PER_PIXEL),
    tolerance_(static_cast<double>(tolerance) * static_cast<double>(UNITS_PER_PIXEL)),
    grid_(extent_) {
    for (std::size_t loop = 0; loop < loops.size(); ++loop) {
        const std::vector<Point>& points = loops[loop].points;
        const std::size_t start = vertices_.size();
        starts_.push_back(start);
        counts_.push_back(points.size());
        for (const Point& point : points) {
            vertices_.push_back({.at = point, .loop = loop});
        }
        for (std::size_t i = 0; i < points.size(); ++i) {
            join({.from = start + i, .to = start + ((i + 1) % points.size())}, {.first = i, .count = 1});
        }
    }
}

/**
 **/
void Simplifier::run() {
    const std::size_t count = vertices_.size();
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        propose(vertex);
    }
    while (!changes_.empty()) {
        const Change change = changes_.top();
        changes_.pop();
        if (current(change) && counts_[vertices_[change.first].loop] > FEWEST && clear(change) && close(change)) {
            apply(change);
        }
    }
}

/**
 **/
std::vector<Point> Simplifier::outline(std::size_t loop) const {
    std::vector<Point> points;
    std::size_t vertex = starts_[loop];
    do {
        points.push_back(vertices_[vertex].at);
        vertex = vertices_[vertex].next;
    } while (vertex != starts_[loop]);
    return points;
}

/**
 **/
void Simplifier::propose(std::size_t vertex) {
    const Vertex& middle = vertices_[vertex];
    const std::int64_t turn = Triangle{vertices_[middle.previous].at, middle.at, vertices_[middle.next].at}.turn();
    if (turn <= 0) {
        changes_.push({.area = -turn, .before = middle.previous, .first = vertex, .second = vertex, .after = middle.next});
        return;
    }
    proposeCorner(vertex);
}

/**
 **/
void Simplifier::proposeCorner(std::size_t vertex) {
    const std::size_t second = vertices_[vertex].next;
    Change change{.before = vertices_[vertex].previous, .first = vertex, .second = second, .after = vertices_[second].next};
    if (change.before == change.after) {
        return;
    }
    if (Triangle{vertices_[vertex].at, vertices_[second].at, vertices_[change.after].at}.turn() <= 0) {
        return;
    }
    if (chooseCorner(&change)) {
        changes_.push(change);
    }
}

/**
 **/
bool Simplifier::chooseCorner(Change* change) const {
    const Point& before = vertices_[change->before].at;
    const Point& first = vertices_[change->first].at;
    const Point& second = vertices_[change->second].at;
    const Point& after = vertices_[change->after].at;

    // where the edge into the first vertex and the edge out of the second meet when they run on
    const Point into = first - before;
    const Point out = after - second;
    const std::int64_t between = Triangle{Point(0), into, out}.turn();
    if (between <= 0) {
        return false;
    }
    const double part = static_cast<double>(Triangle{Point(0), second - before, out}.turn()) / static_cast<double>(between);
    const glm::dvec2 meeting = glm::dvec2(before) + (glm::dvec2(into) * part);
    if (meeting != glm::clamp(meeting, glm::dvec2(0.0), glm::dvec2(extent_))) {
        return false;
    }

    // the meeting is seldom on a whole step, and one of the steps around it is outside both edges
    constexpr std::int64_t AROUND = 2;
    const Point nearest(meeting);
    change->area = std::numeric_limits<std::int64_t>::max();
    for (std::int64_t y = nearest.y - 1; y <= nearest.y + AROUND; ++y) {
        for (std::int64_t x = nearest.x - 1; x <= nearest.x + AROUND; ++x) {
            const Point corner(x, y);
            if (x < 0 || y < 0 || x > extent_.x || y > extent_.y) {
                continue;
            }
            const std::int64_t beforeArea = Triangle{before, corner, first}.turn();
            const std::int64_t middleArea = Triangle{first, corner, second}.turn();
            const std::int64_t afterArea = Triangle{second, corner, after}.turn();
            if (beforeArea < 0 || middleArea <= 0 || afterArea < 0 || Triangle{before, corner, after}.turn() <= 0) {
                continue;
            }
            const std::int64_t area = beforeArea + middleArea + afterArea;
            if (area < change->area) {
                change->area = area;
                change->corner = corner;
            }
        }
    }
    return change->corner.has_value();
}

/**
 **/
bool Simplifier::current(const Change& change) const {
    // a vertex taken out is never put back, so two live vertices that are still joined have been
    // joined since the change was queued
    const Vertex& before = vertices_[change.before];
    const Vertex& first = vertices_[change.first];
    const Vertex& second = vertices_[change.second];
    return before.alive && first.alive && second.alive && before.next == change.first && second.next == change.after &&
        (change.first == change.second || first.next == change.second);
}

/**
 **/
bool Simplifier::clear(const Change& change) const {
    const Point& before = vertices_[change.before].at;
    const Point& first = vertices_[change.first].at;
    const Point& second = vertices_[change.second].at;
    const Point& after = vertices_[change.after].at;
    // without a corner, the first triangle is all that is added, and the others have no area
    const Point corner = change.corner.value_or(after);
    const std::array<Triangle, 3> added{{{before, corner, first}, {first, corner, second}, {second, corner, after}}};

    const Point least = glm::min(glm::min(before, first), glm::min(glm::min(second, after), corner));
    const Point greatest = glm::max(glm::max(before, first), glm::max(glm::max(second, after), corner));
    return std::ranges::none_of(grid_.around({least, greatest}), [&](const Grid::Edge& edge) {
        const Vertex& from = vertices_[edge.from];
        if (!from.alive || from.next != edge.to || edge.from == change.before || edge.from == change.first || edge.from == change.second) {
            return false;
        }
        const auto holds = [&from](const Triangle& triangle) { return triangle.holds(from.at); };
        if (edge.from != change.after && std::ranges::any_of(added, holds)) {
            return true;
        }
        const Segment line{from.at, vertices_[edge.to].at};
        return line.meets({before, corner}) || (change.corner && line.meets({corner, after}));
    });
}

/**
 **/
bool Simplifier::close(const Change& change) const {
    const std::size_t loop = vertices_[change.first].loop;
    const Point& before = vertices_[change.before].at;
    const Point& after = vertices_[change.after].at;
    const Span into = merged(loop, {change.before, change.first});
    if (!change.corner) {
        return follows({before, after}, loop, into);
    }
    return follows({before, *change.corner}, loop, into) &&
        follows({*change.corner, after}, loop, merged(loop, {change.first, change.second}));
}

/**
 **/
bool Simplifier::follows(const Segment& line, std::size_t loop, const Span& span) const {
    const glm::dvec2 from(line.from);
    const double length = glm::distance(from, glm::dvec2(line.to));
    const glm::dvec2 direction = (glm::dvec2(line.to) - from) / length;
    std::size_t hint = 0;
    double along = 0.0;
    while (along < length) {
        // every point as near to this one as its room to the tolerance is within the tolerance too
        const double room = tolerance_ - distance(from + (direction * along), loop, span, &hint);
        if (room < LEAST_ROOM) {
            return false;
        }
        along += room;
    }
    return true;
}

/**
 **/
double Simplifier::distance(const glm::dvec2& point, std::size_t loop, const Span& span, std::size_t* hint) const {
    const std::vector<Point>& corners = loops_.get()[loop].corners;
    const std::size_t start = *hint;
    double least = std::numeric_limits<double>::max();
    const auto measure = [&](std::size_t at) {
        const std::size_t edge = (span.first + at) % corners.size();
        const double found = away(point, {corners[edge], corners[(edge + 1) % corners.size()]});
        if (found < least) {
            least = found;
            *hint = at;
        }
    };
    const std::size_t furthest = std::max(start, span.count - 1 - start);
    for (std::size_t i = 0; i <= furthest && least > tolerance_ / 2.0; ++i) {
        if (start + i < span.count) {
            measure(start + i);
        }
        if (i > 0 && i <= start) {
            measure(start - i);
        }
    }
    return least;
}

/**
 **/
void Simplifier::apply(const Change& change) {
    const std::size_t loop = vertices_[change.first].loop;
    const Span into = merged(loop, {change.before, change.first});
    const Span out = merged(loop, {change.first, change.second});
    vertices_[change.first].alive = false;
    vertices_[change.second].alive = false;
    --counts_[loop];
    starts_[loop] = change.before;
    if (change.corner) {
        const std::size_t corner = vertices_.size();
        vertices_.push_back({.at = *change.corner, .loop = loop});
        join({.from = change.before, .to = corner}, into);
        join({.from = corner, .to = change.after}, out);
        propose(corner);
    } else {
        join({.from = change.before, .to = change.after}, into);
    }
    propose(vertices_[change.before].previous);
    propose(change.before);
    propose(change.after);
}

/**
 **/
void Simplifier::join(const Grid::Edge& edge, const Span& span) {
    Vertex& from = vertices_[edge.from];
    Vertex& to = vertices_[edge.to];
    from.next = edge.to;
    from.span = span;
    to.previous = edge.from;
    grid_.add(edge, {from.at, to.at});
}

/**
 **/
Simplifier::Span Simplifier::merged(std::size_t loop, const std::array<std::size_t, 2>& vertices) const {
    const std::size_t size = loops_.get()[loop].corners.size();
    const Span& earlier = vertices_[vertices[0]].span;
    const Span& later = vertices_[vertices[1]].span;
    const std::size_t offset = (later.first + size - earlier.first) % size;
    return {.first = earlier.first, .count = std::min(size, std::max(earlier.count, offset + later.count))};
}

};  // namespace v3d::image::outline::internal
