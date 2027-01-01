/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Meshed.h"

#include <api/animation/rig/Part.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/Index.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/figure/Shape.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/WireframeVisitor.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "Bent.h"
#include "Posed.h"
#include "Traced.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

namespace {

namespace flat = scene::item::flat;
using scene::item::Component;

/**
 * How large a box at a point is, against the larger side of its mesh.
 **/
constexpr float MARKER = 0.015F;

/**
 * The attachment whose geometry an attachment shows, or nothing for one that is no mesh.
 **/
std::optional<std::size_t> sourceOf(const flat::Setup& setup, std::size_t attachment) {
    const flat::Attachment& shown = setup.attachments[attachment];
    if (std::holds_alternative<flat::Mesh>(shown.shape)) {
        return attachment;
    }
    const auto* const linked = std::get_if<flat::LinkedMesh>(&shown.shape);
    const auto held = linked == nullptr ? setup.attachments.end() : std::ranges::find(setup.attachments, linked->source, &flat::Attachment::id);
    return held == setup.attachments.end() ? std::nullopt : std::optional(static_cast<std::size_t>(held - setup.attachments.begin()));
}

/**
 * The points of a mesh, each with its number among the figure's.
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> pointsOf(const Posed& posed, const Bent& mesh) {
    const v3d::brep::Index first = flat::outline::firstPoint(posed.figure->setup(), mesh.source);
    std::vector<std::pair<v3d::brep::Index, glm::vec3>> points;
    for (std::size_t vertex = 0; vertex < mesh.points.size(); vertex++) {
        if (mesh.points[vertex]) {
            points.emplace_back(first + static_cast<v3d::brep::Index>(vertex), *mesh.points[vertex]);
        }
    }
    return points;
}

/**
 * The edges of a mesh, each with its number among the figure's.
 **/
std::vector<Wire> wiresOf(const Posed& posed, const Bent& mesh) {
    const v3d::brep::Index first = flat::outline::firstEdge(posed.figure->setup(), mesh.source);
    const std::vector<flat::outline::Ends> ends = flat::outline::endsOf(*mesh.geometry);
    const std::vector<bool>* const fixed = mesh.geometry->attributes().values<bool>(v3d::brep::flat::FIXED);
    std::vector<Wire> wires;
    for (std::size_t edge = 0; edge < ends.size(); edge++) {
        const std::optional<glm::vec3>& from = mesh.points[ends[edge][0]];
        const std::optional<glm::vec3>& to = mesh.points[ends[edge][1]];
        if (from && to) {
            wires.push_back({ .part = first + static_cast<v3d::brep::Index>(edge), .from = *from, .to = *to,
                .fixed = fixed != nullptr && edge < fixed->size() && (*fixed)[edge] });
        }
    }
    return wires;
}

/**
 * Draw a box at each point of a mesh.
 **/
void mark(const std::vector<std::pair<v3d::brep::Index, glm::vec3>>& points, unsigned int figure, const scene::item::Components& components,
    v3d::render::realtime::canvas::Line* canvas) {
    if (points.empty()) {
        return;
    }
    glm::vec3 low = points.front().second;
    glm::vec3 high = low;
    for (const auto& [part, point] : points) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    const float across = std::max(high.x - low.x, high.y - low.y);
    const glm::vec3 corner((across > 0.0F ? across : 1.0F) * MARKER);
    for (const auto& [part, point] : points) {
        canvas->box(point - corner, point + corner, components.selected(figure, Component::Vertex, part) ? WireframeVisitor::selection : OUTLINE);
    }
}

};  // namespace

/**
 **/
std::optional<Bent> bentOf(const Posed& posed, const v3d::animation::rig::Part& part) {
    const flat::Setup& setup = posed.figure->setup();
    const std::optional<std::size_t> source =
        part.kind == v3d::animation::rig::Part::Kind::Mesh ? sourceOf(setup, part.attachment) : std::nullopt;
    if (!source) {
        return std::nullopt;
    }
    const v3d::brep::BRep& geometry = *setup.attachments[*source].geometry();
    Bent bent{ .source = *source, .geometry = &geometry, .points = {} };
    bent.points.resize(geometry.vertexCount());
    const std::vector<v3d::brep::Index> vertices = scene::figure::vertexOfEach(geometry);
    for (std::size_t point = 0; point < vertices.size() && point < part.positions.size(); point++) {
        bent.points[vertices[point]] = glm::vec3(part.positions[point], 0.0F);
    }
    return bent;
}

/**
 **/
std::vector<Bent> meshesOf(const Posed& posed) {
    std::vector<Bent> meshes;
    for (const v3d::animation::rig::Part& part : posed.parts) {
        if (!posed.open(part.slot)) {
            continue;
        }
        if (std::optional<Bent> bent = bentOf(posed, part)) {
            meshes.push_back(std::move(*bent));
        }
    }
    return meshes;
}

/**
 **/
bool showsWires(const ViewPort::Visible& visible) noexcept {
    // a view shows control points under the Handle mask too, which takes none of a mesh
    return visible.figures && visible.parts && (visible.controls || visible.marked);
}

/**
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> meshPoints(const Posed& posed) {
    std::vector<std::pair<v3d::brep::Index, glm::vec3>> points;
    for (const Bent& mesh : meshesOf(posed)) {
        const std::vector<std::pair<v3d::brep::Index, glm::vec3>> own = pointsOf(posed, mesh);
        points.insert(points.end(), own.begin(), own.end());
    }
    return points;
}

/**
 **/
std::vector<Wire> meshEdges(const Posed& posed) {
    std::vector<Wire> wires;
    for (const Bent& mesh : meshesOf(posed)) {
        const std::vector<Wire> own = wiresOf(posed, mesh);
        wires.insert(wires.end(), own.begin(), own.end());
    }
    return wires;
}

/**
 **/
void drawMeshes(const Posed& posed, const ViewPort::Visible& visible, const scene::item::Components& components, v3d::render::realtime::canvas::Line* canvas) {
    if (!showsWires(visible)) {
        return;
    }
    const unsigned int id = posed.figure->id();
    for (const Bent& mesh : meshesOf(posed)) {
        for (const Wire& wire : wiresOf(posed, mesh)) {
            const glm::vec4& colour = wire.fixed ? FIXED_EDGE : OUTLINE;
            canvas->line(wire.from, wire.to, components.selected(id, Component::Edge, wire.part) ? WireframeVisitor::selection : colour);
        }
        if (visible.controls) {
            mark(pointsOf(posed, mesh), id, components, canvas);
        }
    }
}

};  // namespace v3d::editor::view::figure
