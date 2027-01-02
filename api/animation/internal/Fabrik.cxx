/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fabrik.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include "Chain.h"

namespace v3d::animation::internal {

namespace {

/**
 * The most passes a solve makes. A chain that bends well within its reach needs about 20.
 **/
constexpr int PASSES = 32;

/**
 * How many times a share is halved, which takes it to the last bits of a double.
 **/
constexpr int HALVINGS = 50;

/**
 * The most a chain's own bend is grown to close what the passes left.
 **/
constexpr double MOST_GROWTH = 16.0;

/**
 * A chain that stands nearer its line than this fraction of its reach is given an arc, the more the
 * nearer it stands.
 **/
constexpr double FLAT = 0.05;

/**
 * A chain that leans to one side by less than this fraction of its reach has no side of its own.
 **/
constexpr double EVEN = 1e-4;

/**
 * A tip nearer the start than this fraction of the reach has no direction to read.
 **/
constexpr double NEAR = 1e-3;

glm::dvec3 unitOr(const glm::dvec3& vector, const glm::dvec3& other) {
    const double length = glm::length(vector);
    return length > std::numeric_limits<double>::min() ? vector / length : other;
}

/**
 * Half the angle of an arc whose ends stand a fraction of its length apart.
 **/
double arcOf(double fraction) {
    // the sine of an angle falls short of it by about a sixth of its cube, which is near enough to
    // start the passes from
    constexpr double TERM = 6.0;
    return std::sqrt(TERM * std::max(1.0 - fraction, 0.0));
}

};  // namespace

Fabrik::Fabrik(const std::vector<Segment>& segments) :
    segments_(segments) {
    for (std::size_t index = 0; index < segments_.size(); index++) {
        reach_ += segments_[index].length;
        if (segments_[index].length > segments_[longest_].length) {
            longest_ = index;
        }
    }
}

const std::vector<Fabrik::Segment>& Fabrik::segments() const noexcept {
    return segments_;
}

double Fabrik::reach() const noexcept {
    return reach_;
}

glm::dvec3 Fabrik::tip() const {
    glm::dvec3 end(0.0);
    for (const Segment& segment : segments_) {
        end += segment.direction * segment.length;
    }
    return end;
}

glm::dvec3 Fabrik::along() const {
    const glm::dvec3 end = tip();
    return glm::length(end) > reach_ * NEAR ? glm::normalize(end) : segments_.front().direction;
}

std::optional<glm::dvec3> Fabrik::side() const {
    const glm::dvec3 line = along();
    glm::dvec3 start(0.0);
    glm::dvec3 lean(0.0);
    for (const Segment& segment : segments_) {
        const glm::dvec3 end = start + (segment.direction * segment.length);
        lean += (start + end) * (segment.length * 0.5);
        start = end;
    }
    lean -= line * glm::dot(line, lean);
    const double size = glm::length(lean);
    if (size > reach_ * reach_ * EVEN) {
        return lean / size;
    }
    return std::nullopt;
}

void Fabrik::turn(const glm::dquat& by) {
    for (Segment& segment : segments_) {
        segment.direction = glm::normalize(by * segment.direction);
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then what holds it back
double Fabrik::softened(double distance, double reach, float softness) {
    const auto asked = static_cast<float>(distance);
    return distance - (asked - Chain::softened(asked, static_cast<float>(reach), softness));
}

double Fabrik::spread(const glm::dvec3& line) const {
    glm::dvec3 start(0.0);
    double sum = 0.0;
    for (const Segment& segment : segments_) {
        const glm::dvec3 end = start + (segment.direction * segment.length);
        const glm::dvec3 off = end - (line * glm::dot(line, end));
        sum += glm::dot(off, off) * segment.length;
        start = end;
    }
    return std::sqrt(sum / reach_) / reach_;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the line, how far along it, its side
void Fabrik::solve(const glm::dvec3& onto, double distance, const glm::dvec3& side) {
    const double least = std::max((2.0 * segments_[longest_].length) - reach_, 0.0);
    const double held = std::max(distance, least);
    if (held >= reach_) {
        for (Segment& segment : segments_) {
            segment.direction = onto;
        }
        return;
    }
    arch(onto, held, side);
    const glm::dvec3 goal = onto * held;
    for (int made = 0; made < PASSES && glm::distance(tip(), goal) > reach_ * TOLERANCE; made++) {
        pass(goal);
    }
    fit(onto, held);

    // the passes leave the tip a little to one side of the line
    const glm::dvec3 end = tip();
    const double size = glm::length(end);
    if (size > reach_ * NEAR && glm::dot(end, onto) > 0.0) {
        turn(glm::normalize(glm::dquat(size + glm::dot(end, onto), glm::cross(end, onto))));
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - as solve() takes them
void Fabrik::arch(const glm::dvec3& onto, double distance, const glm::dvec3& side) {
    const double flat = 1.0 - (spread(onto) / FLAT);
    if (flat <= 0.0) {
        return;
    }
    // a chain whose tip is at the distance already is given no arc, so it stays as it is
    const double angle = flat * std::abs(arcOf(distance / reach_) - arcOf(glm::length(tip()) / reach_));
    const glm::dvec3 axis = glm::cross(onto, side);
    double passed = 0.0;
    for (Segment& segment : segments_) {
        const double middle = (passed + (segment.length * 0.5)) / reach_;
        passed += segment.length;
        segment.direction = glm::normalize(glm::angleAxis(angle * (1.0 - (2.0 * middle)), axis) * segment.direction);
    }
}

void Fabrik::pass(const glm::dvec3& goal) {
    // the places from the start, which the way back from the tip reads before it moves them
    glm::dvec3 place = tip();
    glm::dvec3 end = goal;
    for (std::size_t index = segments_.size(); index-- > 0;) {
        Segment& segment = segments_[index];
        place -= segment.direction * segment.length;
        segment.direction = unitOr(end - place, segment.direction);
        end -= segment.direction * segment.length;
    }
    // then the places from where the tip's side put the start
    glm::dvec3 start(0.0);
    for (Segment& segment : segments_) {
        end += segment.direction * segment.length;
        segment.direction = unitOr(end - start, segment.direction);
        start += segment.direction * segment.length;
    }
}

void Fabrik::fit(const glm::dvec3& onto, double distance) {
    const std::vector<Segment> passed = segments_;
    // at 0 the chain is straight, at 1 it is as the passes left it, and past that it bends further
    const auto opened = [&](std::size_t index, double share) {
        return unitOr(onto + ((passed[index].direction - onto) * share), onto);
    };
    const auto distanceAt = [&](double share) {
        glm::dvec3 end(0.0);
        for (std::size_t index = 0; index < passed.size(); index++) {
            end += opened(index, share) * passed[index].length;
        }
        return glm::length(end);
    };
    double open = 0.0;
    double closed = 1.0;
    while (closed <= MOST_GROWTH && distanceAt(closed) > distance) {
        open = closed;
        closed *= 2.0;
    }
    if (closed <= MOST_GROWTH) {
        search(opened, distance, open, closed);
    } else if (segments_[longest_].length * 2.0 > reach_) {
        // at 1 the longest segment points at the target and every other one points back
        const auto folded = [&](std::size_t index, double share) {
            const glm::dvec3 back = index == longest_ ? onto : -onto;
            return unitOr((passed[index].direction * (1.0 - share)) + (back * share), back);
        };
        search(folded, distance, 0.0, 1.0);
    }
}

template <typename Bent>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then the two shares
void Fabrik::search(const Bent& bent, double distance, double open, double closed) {
    const auto bendTo = [&](double share) {
        for (std::size_t index = 0; index < segments_.size(); index++) {
            segments_[index].direction = bent(index, share);
        }
    };
    for (int made = 0; made < HALVINGS; made++) {
        const double middle = (open + closed) * 0.5;
        bendTo(middle);
        (glm::length(tip()) > distance ? open : closed) = middle;
    }
    bendTo(closed);
}

};  // namespace v3d::animation::internal
