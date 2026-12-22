/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Measured.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "Basis.h"
#include "Curve.h"
#include "Segment.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::curve {

namespace {

constexpr float THIRD = 1.0F / 3.0F;
constexpr float SIXTH = 1.0F / 6.0F;

/**
 * Where Gauss-Legendre quadrature samples an interval from -1 to 1, and the weight of each sample.
 **/
constexpr std::array<float, 5> SAMPLES{ 0.0F, -0.5384693F, 0.5384693F, -0.9061798F, 0.9061798F };
constexpr std::array<float, 5> WEIGHTS{ 0.5688889F, 0.4786287F, 0.4786287F, 0.2369269F, 0.2369269F };

};  // namespace

Measured::Measured(const Curve& curve) :
    Measured(toBasis(curve, SPLIT)) {
}

Measured::Measured(const BasisCurve& curve) :
    segments_(segmentsOf(curve)),
    periodic_(curve.periodic) {
    lengths_.reserve((segments_.size() * PIECES) + 1);
    lengths_.push_back(0.0F);
    constexpr float WIDTH = 1.0F / static_cast<float>(PIECES);
    for (const Segment& segment : segments_) {
        for (std::size_t piece = 0; piece < PIECES; piece++) {
            const float start = static_cast<float>(piece) * WIDTH;
            lengths_.push_back(lengths_.back() + between(segment, start, start + WIDTH));
        }
    }
}

std::vector<Measured::Segment> Measured::segmentsOf(const BasisCurve& curve) {
    const std::vector<glm::vec3>& points = curve.points;
    const std::size_t count = points.size();
    auto at = [&](std::size_t index) { return points[index % count]; };
    std::vector<Segment> segments;
    switch (curve.basis) {
        case Basis::Linear:
            for (std::size_t from = 0; from < (curve.periodic ? count : count - 1); from++) {
                const glm::vec3 step = (at(from + 1) - at(from)) * THIRD;
                segments.push_back({ at(from), at(from) + step, at(from + 1) - step, at(from + 1) });
            }
            break;
        case Basis::Bezier:
            for (std::size_t from = 0; from + 2 < count; from += 3) {
                segments.push_back({ at(from), at(from + 1), at(from + 2), at(from + 3) });
            }
            break;
        case Basis::CatmullRom:
            for (std::size_t from = 0; from < (curve.periodic ? count : count - 3); from++) {
                const glm::vec3 leave = (at(from + 2) - at(from)) * SIXTH;
                const glm::vec3 arrive = (at(from + 3) - at(from + 1)) * SIXTH;
                segments.push_back({ at(from + 1), at(from + 1) + leave, at(from + 2) - arrive, at(from + 2) });
            }
            break;
    }
    return segments;
}

glm::vec3 Measured::derivative(const Segment& segment, float t) {
    const glm::vec3 leave = segment[1] - segment[0];
    const glm::vec3 middle = segment[2] - segment[1];
    const glm::vec3 arrive = segment[3] - segment[2];
    constexpr float DEGREE = 3.0F;
    return DEGREE * glm::mix(glm::mix(leave, middle, t), glm::mix(middle, arrive, t), t);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - from, then to
float Measured::between(const Segment& segment, float from, float to) {
    const float half = (to - from) * 0.5F;
    const float middle = (to + from) * 0.5F;
    float sum = 0.0F;
    for (std::size_t sample = 0; sample < SAMPLES.size(); sample++) {
        sum += WEIGHTS[sample] * glm::length(derivative(segment, middle + (half * SAMPLES[sample])));
    }
    return sum * half;
}

float Measured::length(void) const noexcept {
    return lengths_.back();
}

std::size_t Measured::segments(void) const noexcept {
    return segments_.size();
}

bool Measured::closed(void) const noexcept {
    return periodic_;
}

Measured::Place Measured::at(float distance) const {
    const float whole = length();
    if (!std::isfinite(whole) || whole <= std::numeric_limits<float>::min()) {
        return { .position = segments_.front().front() };
    }
    if (!std::isfinite(distance)) {
        return on(0.0F);
    }
    if (periodic_) {
        const float round = std::fmod(distance, whole);
        return on(round < 0.0F ? round + whole : round);
    }
    const float held = std::clamp(distance, 0.0F, whole);
    Place place = on(held);
    place.position += place.direction * (distance - held);
    return place;
}

Measured::Place Measured::on(float distance) const {
    // a search on the side that has length skips any piece that has none
    const auto end = distance > 0.0F ? std::ranges::lower_bound(lengths_, distance) : std::ranges::upper_bound(lengths_, distance);
    const auto next = std::clamp<std::ptrdiff_t>(end - lengths_.begin(), 1, static_cast<std::ptrdiff_t>(lengths_.size()) - 1);
    const auto index = static_cast<std::size_t>(next) - 1;
    const Segment& segment = segments_[index / PIECES];
    const float start = static_cast<float>(index % PIECES) / static_cast<float>(PIECES);
    const float stop = start + (1.0F / static_cast<float>(PIECES));
    const float size = lengths_[index + 1] - lengths_[index];
    const float wanted = distance - lengths_[index];

    // Newton's method on the length, from where the point would be if it moved evenly
    constexpr int STEPS = 4;
    float t = std::lerp(start, stop, wanted / size);
    for (int step = 0; step < STEPS; step++) {
        const float speed = glm::length(derivative(segment, t));
        if (speed <= std::numeric_limits<float>::min()) {
            break;
        }
        t = std::clamp(t + ((wanted - between(segment, start, t)) / speed), start, stop);
    }

    // a handle on its own point stops the curve there, so its direction is read from either side
    constexpr float STOPPED = 1e-3F;
    constexpr float ASIDE = 1e-2F;
    const auto point = [&segment](float where) { return bezierAt(segment[0], segment[1], segment[2], segment[3], where); };
    glm::vec3 heading = derivative(segment, t);
    if (glm::length(heading) <= STOPPED * size * static_cast<float>(PIECES)) {
        heading = point(std::min(t + ASIDE, 1.0F)) - point(std::max(t - ASIDE, 0.0F));
    }
    const float speed = glm::length(heading);
    return { .position = point(t), .direction = speed > 0.0F ? heading / speed : glm::vec3(0.0F) };
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the segment, then where in it
float Measured::along(std::size_t segment, float t) const {
    const float held = t > 0.0F ? std::min(t, 1.0F) : 0.0F;
    const auto whole = static_cast<std::size_t>(held * static_cast<float>(PIECES));  // checked: held is from 0 to 1, whatever t is
    const std::size_t piece = std::min(whole, PIECES - 1);
    return lengths_[(segment * PIECES) + piece] + between(segments_[segment], static_cast<float>(piece) / static_cast<float>(PIECES), held);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - where from, then how far away
float Measured::reach(float from, float span) const {
    constexpr int STEPS = 64;
    constexpr float CLOSE = 1e-5F;
    const glm::vec3 origin = at(from).position;
    // The straight distance grows no faster than the length along the curve, so stepping on by
    // what is missing never passes the first place that is far enough.
    float distance = from;
    float missing = span;
    for (int step = 0; step < STEPS && missing > CLOSE * span; step++) {
        distance += missing;
        if (periodic_ && distance > from + length()) {
            return from + span;
        }
        missing = span - glm::length(at(distance).position - origin);
    }
    return distance;
}

};  // namespace v3d::curve
