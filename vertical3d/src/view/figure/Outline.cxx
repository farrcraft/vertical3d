/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Outline.h"

#include <api/animation/rig/Part.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include "Hit.h"
#include "Meshed.h"
#include "Posed.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

namespace {

/**
 * How many corners a triangle has.
 **/
constexpr std::size_t CORNERS = 3;

using Edge = std::pair<std::uint16_t, std::uint16_t>;

/**
 * The edges of a part that only one of its triangles has.
 **/
std::vector<Edge> boundary(const v3d::animation::rig::Part& part) {
    const std::span<const std::uint16_t> corners = triangles(part);
    std::map<Edge, int> uses;
    for (std::size_t first = 0; first + CORNERS <= corners.size(); first += CORNERS) {
        for (std::size_t corner = 0; corner < CORNERS; corner++) {
            const std::pair<const std::uint16_t&, const std::uint16_t&> ends = std::minmax(corners[first + corner], corners[first + ((corner + 1) % CORNERS)]);
            uses[Edge(ends.first, ends.second)]++;
        }
    }
    std::vector<Edge> edges;
    for (const auto& [edge, count] : uses) {
        if (count == 1) {
            edges.push_back(edge);
        }
    }
    return edges;
}

};  // namespace

/**
 **/
void outline(const std::vector<Posed>& figures, const glm::mat4& toward, const ViewPort::Visible& visible, const glm::vec4& colour,
    v3d::render::realtime::canvas::Line* canvas) {
    if (!visible.figures) {
        return;
    }
    for (const Posed& posed : figures) {
        canvas->push();
        canvas->transform(toward * posed.world);
        for (const v3d::animation::rig::Part& part : posed.parts) {
            const bool traced = part.kind == v3d::animation::rig::Part::Kind::Mesh && showsWires(visible);
            if (traced || !posed.open(part.slot)) {
                continue;
            }
            for (const Edge& edge : boundary(part)) {
                canvas->line(glm::vec3(part.positions[edge.first], 0.0F), glm::vec3(part.positions[edge.second], 0.0F), colour);
            }
        }
        canvas->pop();
    }
}

};  // namespace v3d::editor::view::figure
