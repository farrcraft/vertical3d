/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Aimed.h"

#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "Bent.h"
#include "Hit.h"
#include "Meshed.h"
#include "Posed.h"
#include "SeenPlane.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

namespace {

namespace outline = scene::item::flat::outline;

/**
 * The edges of a mesh that are fixed or are of an outline, which one face alone has, and whether
 * each is a fixed one.
 **/
std::vector<std::pair<outline::Ends, bool>> linesOf(const v3d::brep::BRep& geometry) {
    std::vector<int> faces(geometry.fullEdgeCount(), 0);
    for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
        for (const v3d::brep::Index half : v3d::brep::faceLoop(geometry, face)) {
            faces[geometry.edge(half)->fullEdge()]++;
        }
    }
    const std::vector<outline::Ends> ends = outline::endsOf(geometry);
    const std::vector<bool>* const marks = geometry.attributes().values<bool>(v3d::brep::flat::FIXED);
    std::vector<std::pair<outline::Ends, bool>> lines;
    for (std::size_t edge = 0; edge < ends.size(); edge++) {
        const bool fixed = marks != nullptr && edge < marks->size() && (*marks)[edge];
        if (fixed || faces[edge] == 1) {
            lines.emplace_back(ends[edge], fixed);
        }
    }
    return lines;
}

/**
 * Keep the nearest point of a mesh, if it is nearer than any before it.
 **/
void nearPoint(const SeenPlane& plane, const Bent& mesh, const glm::vec2& position, float* reach, std::optional<Aimed>* found) {
    for (std::size_t vertex = 0; vertex < mesh.points.size(); vertex++) {
        if (!mesh.points[vertex]) {
            continue;
        }
        const glm::vec2 place(*mesh.points[vertex]);
        const std::optional<float> away = plane.away(place, position);
        if (away && *away <= *reach) {
            *reach = *away;
            *found = Aimed{ .source = mesh.source, .kind = Aimed::Kind::Point, .point = static_cast<v3d::brep::Index>(vertex), .world = plane.world(place) };
        }
    }
}

/**
 * Keep the nearest edge of a mesh, if it is nearer than any before it.
 **/
void nearEdge(const SeenPlane& plane, const Bent& mesh, const glm::vec2& position, float* reach, std::optional<Aimed>* found) {
    const std::optional<glm::vec2> at = plane.at(position);
    if (!at) {
        return;
    }
    for (const auto& [ends, fixed] : linesOf(*mesh.geometry)) {
        if (!mesh.points[ends[0]] || !mesh.points[ends[1]]) {
            continue;
        }
        const glm::vec2 from(*mesh.points[ends[0]]);
        const glm::vec2 along = glm::vec2(*mesh.points[ends[1]]) - from;
        const float length = glm::dot(along, along);
        const float share = length > 0.0F ? glm::dot(*at - from, along) / length : 0.0F;
        if (share <= 0.0F || share >= 1.0F) {
            continue;
        }
        const glm::vec2 place = from + (along * share);
        const std::optional<float> away = plane.away(place, position);
        if (away && *away <= *reach) {
            *reach = *away;
            *found = Aimed{ .source = mesh.source, .kind = Aimed::Kind::Edge, .ends = ends, .share = share, .fixed = fixed, .world = plane.world(place) };
        }
    }
}

/**
 * The place inside a mesh that is shown at a place of the plane.
 **/
std::optional<Aimed> insideOf(const SeenPlane& plane, const Bent& mesh, const glm::vec2& at) {
    const auto known = [&mesh](v3d::brep::Index corner) { return mesh.points[corner].has_value(); };
    for (v3d::brep::Index face = 0; face < mesh.geometry->faceCount(); face++) {
        for (const std::array<v3d::brep::Index, 3>& corners : v3d::brep::triangulateFace(*mesh.geometry, face)) {
            if (!std::ranges::all_of(corners, known)) {
                continue;
            }
            const std::optional<glm::vec3> shares =
                within({ glm::vec2(*mesh.points[corners[0]]), glm::vec2(*mesh.points[corners[1]]), glm::vec2(*mesh.points[corners[2]]) }, at);
            if (!shares) {
                continue;
            }
            glm::vec2 own(0.0F);
            for (std::size_t corner = 0; corner < corners.size(); corner++) {
                own += glm::vec2(mesh.geometry->vertex(corners[corner])->point()) * (*shares)[static_cast<glm::vec3::length_type>(corner)];
            }
            return Aimed{ .source = mesh.source, .kind = Aimed::Kind::Inside, .inside = own, .world = plane.world(at) };
        }
    }
    return std::nullopt;
}

};  // namespace

/**
 **/
std::optional<Aimed> aimedAt(const std::vector<Posed>& figures, const ViewPort& view, const glm::vec2& position, float reach, const v3d::brep::BRep* only) {
    const glm::vec4& region = view.region();
    if (position.x < region.x || position.x >= region.x + region.z || position.y < region.y || position.y >= region.y + region.w) {
        return std::nullopt;
    }
    v3d::type::camera::Camera& camera = *view.camera();
    // the camera as it stands, which may have moved since the last frame
    camera.createProjection();
    camera.createView();

    std::optional<Aimed> point;
    std::optional<Aimed> edge;
    std::optional<Aimed> inside;
    float toPoint = reach;
    float toEdge = reach;
    for (const Posed& posed : figures) {
        const SeenPlane plane(camera, region, posed.world);
        const std::optional<glm::vec2> at = plane.at(position);
        const std::optional<glm::vec2> beside = plane.at(position + glm::vec2(1.0F, 0.0F));
        if (!at || !beside) {
            continue;
        }
        const auto finish = [&](std::optional<Aimed>* found) {
            if (*found && !(*found)->figure) {
                (*found)->figure = posed.figure;
                (*found)->geometry = posed.figure->setup().attachments[(*found)->source].geometry();
                (*found)->pixel = glm::distance(plane.world(*at), plane.world(*beside));
            }
        };
        for (const Bent& mesh : meshesOf(posed)) {
            if (only != nullptr && mesh.geometry != only) {
                continue;
            }
            nearPoint(plane, mesh, position, &toPoint, &point);
            nearEdge(plane, mesh, position, &toEdge, &edge);
            if (const std::optional<Aimed> found = insideOf(plane, mesh, *at)) {
                inside = found;
            }
        }
        finish(&point);
        finish(&edge);
        finish(&inside);
    }
    if (point) {
        return point;
    }
    return edge ? edge : inside;
}

};  // namespace v3d::editor::view::figure
