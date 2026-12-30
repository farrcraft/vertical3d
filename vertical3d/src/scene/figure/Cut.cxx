/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cut.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace rig = v3d::animation::rig;

};  // namespace

/**
 **/
Cut Cut::of(const rig::Part& part, const rig::PolygonClip& clip) {
    Cut made;
    std::vector<std::vector<rig::PolygonClip::Weights>> kept;
    for (std::size_t first = 0; first + 2 < part.indices.size(); first += 3) {
        const std::array<std::uint32_t, 3> corners{ part.indices[first], part.indices[first + 1], part.indices[first + 2] };
        const std::array<glm::vec2, 3> triangle{ part.positions[corners[0]], part.positions[corners[1]], part.positions[corners[2]] };
        clip.cut(triangle, &kept);
        for (const std::vector<rig::PolygonClip::Weights>& polygon : kept) {
            const std::uint32_t start = static_cast<std::uint32_t>(made.points.size());
            for (const rig::PolygonClip::Weights& weights : polygon) {
                made.points.push_back({ .corners = corners, .weights = weights });
            }
            for (std::uint32_t corner = 2; corner < polygon.size(); corner++) {
                made.indices.insert(made.indices.end(), { start, start + corner - 1, start + corner });
            }
        }
    }
    return made;
}

/**
 **/
Cut Cut::whole(const rig::Part& part) {
    Cut made;
    for (std::uint32_t point = 0; point < part.positions.size(); point++) {
        made.points.push_back({ .corners = { point, point, point } });
    }
    made.indices.assign(part.indices.begin(), part.indices.end());
    return made;
}

};  // namespace v3d::editor::scene::figure
