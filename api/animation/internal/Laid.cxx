/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Laid.h"

#include <api/animation/constraint/Layout.h>
#include <api/curve/Measured.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <vector>

#include "Numbers.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

bool Laid::possible(const curve::Measured& curve) {
    return std::isfinite(curve.length()) && curve.length() > std::numeric_limits<float>::min();
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then the length it is out of
float Laid::distance(const curve::Measured& curve, float given, float whole) const {
    if (segments.empty()) {
        return given;
    }
    // a closed curve goes round, and an open one is measured truly past either end
    const float rounds = curve.closed() ? std::floor(given / whole) : 0.0F;
    const float before = rounds * curve.length();
    float left = given - (rounds * whole);
    if (left < 0.0F) {
        return before + left;
    }
    for (std::size_t segment = 0; segment < segments.size(); segment++) {
        if (left <= segments[segment] && segments[segment] > 0.0F) {
            return before + curve.along(segment, left / segments[segment]);
        }
        left -= segments[segment];
    }
    return before + curve.length() + left;
}

std::vector<curve::Measured::Place> Laid::places(const curve::Measured& curve, const std::vector<float>& lengths) const {
    using Measure = constraint::Layout::Measure;
    const float whole = segments.empty() ? curve.length() : std::accumulate(segments.begin(), segments.end(), 0.0F);
    const float start = finiteOr(position, 0.0F) * (layout.position == Measure::Fraction ? whole : 1.0F);
    const float gap = finiteOr(spacing, 0.0F) * (layout.spacing == Measure::Fraction ? whole : 1.0F);
    std::vector<curve::Measured::Place> laid;
    laid.reserve(lengths.size());
    if (layout.turn == constraint::Layout::Turn::Tangent) {
        for (std::size_t joint = 0; joint < lengths.size(); joint++) {
            laid.push_back(curve.at(distance(curve, start + (gap * static_cast<float>(joint)), whole)));
        }
        return laid;
    }
    float along = distance(curve, start, whole);
    for (const float length : lengths) {
        curve::Measured::Place place = curve.at(along);
        if (std::isfinite(length) && length > std::numeric_limits<float>::min()) {
            along = curve.reach(along, length);
            const glm::vec3 across = curve.at(along).position - place.position;
            const float size = glm::length(across);
            if (size > std::numeric_limits<float>::min()) {
                place.direction = across / size;
            }
        }
        laid.push_back(place);
        along += gap;
    }
    return laid;
}

};  // namespace v3d::animation::internal
