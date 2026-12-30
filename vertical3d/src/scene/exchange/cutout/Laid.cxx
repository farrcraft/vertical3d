/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Laid.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

namespace v3d::editor::scene::exchange::cutout {

namespace {

using Triangle = Laid::Triangle;

/**
 * The edges of a triangle, each as the points it runs from and to.
 **/
std::array<std::pair<std::uint32_t, std::uint32_t>, 3> edgesOf(const Triangle& triangle) {
    return { { { triangle[0], triangle[1] }, { triangle[1], triangle[2] }, { triangle[2], triangle[0] } } };
}

};  // namespace

/**
 **/
Laid Laid::of(const std::vector<std::uint16_t>& indices, std::size_t points) {
    Laid laid;
    std::vector<Triangle> read;
    std::vector<bool> used(points, false);
    for (std::size_t at = 0; at + 2 < indices.size(); at += 3) {
        const Triangle triangle{ indices[at], indices[at + 1], indices[at + 2] };
        if (triangle[0] == triangle[1] || triangle[1] == triangle[2] || triangle[2] == triangle[0] || std::ranges::max(triangle) >= points) {
            continue;
        }
        read.push_back(triangle);
        for (const std::uint32_t point : triangle) {
            used[point] = true;
        }
    }
    std::vector<std::uint32_t> placeOf(points, 0);
    for (std::uint32_t point = 0; point < points; point++) {
        if (used[point]) {
            placeOf[point] = static_cast<std::uint32_t>(laid.points.size());
            laid.points.push_back(point);
        }
    }
    std::set<std::pair<std::uint32_t, std::uint32_t>> taken;
    const auto fits = [&taken](const Triangle& triangle) {
        return std::ranges::none_of(edgesOf(triangle), [&taken](const auto& edge) { return taken.contains(edge); });
    };
    for (const Triangle& each : read) {
        Triangle triangle{ placeOf[each[0]], placeOf[each[1]], placeOf[each[2]] };
        const Triangle over{ triangle[0], triangle[2], triangle[1] };
        if (!fits(triangle) && fits(over)) {
            triangle = over;
        }
        const auto edges = edgesOf(triangle);
        for (std::size_t corner = 0; corner < edges.size(); corner++) {
            if (taken.contains(edges[corner])) {
                laid.points.push_back(laid.points[triangle[corner]]);
                triangle[corner] = static_cast<std::uint32_t>(laid.points.size() - 1);
                laid.split = true;
            }
        }
        for (const auto& edge : edgesOf(triangle)) {
            taken.insert(edge);
        }
        laid.triangles.push_back(triangle);
    }
    return laid;
}

};  // namespace v3d::editor::scene::exchange::cutout
