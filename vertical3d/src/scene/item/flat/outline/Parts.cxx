/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parts.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>

#include "Grip.h"
#include "Path.h"
#include "Point.h"
#include "Spot.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat::outline {

namespace {

/**
 * Two handle numbers for every point, the left one first.
 **/
constexpr v3d::brep::Index HANDLES = 2;

/**
 * Which of a path's point's controls the point itself is, after its left handle.
 **/
constexpr std::size_t MIDDLE = 1;

/**
 * Where a control goes, or where it is when that is nowhere finite.
 **/
glm::vec3 landed(const Moved& moved, std::size_t control, const glm::vec3& from) {
    const glm::vec2 to = moved(control, glm::vec2(from));
    return std::isfinite(to.x) && std::isfinite(to.y) ? glm::vec3(to, 0.0F) : from;
}

/**
 * Move some vertices of a copy of a geometry, and bring its faces' normals up to date.
 **/
boost::shared_ptr<v3d::brep::BRep> reshaped(const v3d::brep::BRep& geometry, const std::set<std::size_t>& vertices, const Moved& moved) {
    const boost::shared_ptr<v3d::brep::BRep> made = boost::make_shared<v3d::brep::BRep>(geometry);
    for (const std::size_t each : vertices) {
        v3d::brep::Vertex* const vertex = made->vertex(static_cast<v3d::brep::Index>(each));
        vertex->point(landed(moved, each, vertex->point()));
    }
    for (v3d::brep::Index face = 0; face < made->faceCount(); face++) {
        // a face squashed flat has no normal, and keeps the one it had
        if (const glm::vec3 normal = v3d::brep::newellNormal(*made, face); normal != glm::vec3(0.0F)) {
            made->face(face)->normal(normal);
        }
    }
    made->touch();
    return made;
}

/**
 * Move a point, and turn it as a short step in its direction turns.
 **/
void carry(Point* point, const Moved& moved) {
    const float turn = glm::radians(point->rotation);
    const glm::vec3 from(point->translation, 0.0F);
    const glm::vec2 before(std::cos(turn), std::sin(turn));
    const glm::vec2 to(landed(moved, 0, from));
    const glm::vec2 after = glm::vec2(landed(moved, 0, from + glm::vec3(before, 0.0F))) - to;
    point->translation = to;
    const float angle = glm::degrees(std::atan2((before.x * after.y) - (before.y * after.x), glm::dot(before, after)));
    // a move that does not turn it still rounds
    constexpr float LEAST = 1e-3F;
    if (std::isfinite(angle) && std::abs(angle) > LEAST) {
        point->rotation += angle;
    }
}

};  // namespace

/**
 **/
std::size_t pointCount(const Attachment& attachment) {
    if (std::holds_alternative<Mesh>(attachment.shape)) {
        return 0;
    }
    if (const boost::shared_ptr<v3d::brep::BRep> geometry = attachment.geometry()) {
        return geometry->vertexCount();
    }
    if (const auto* const path = std::get_if<Path>(&attachment.shape)) {
        return std::get<v3d::curve::Bezier>(path->curve.shape).points.size();
    }
    return std::holds_alternative<Point>(attachment.shape) ? 1 : 0;
}

/**
 **/
v3d::brep::Index firstPoint(const Setup& setup, std::size_t attachment) {
    std::size_t first = 0;
    for (std::size_t each = 0; each < attachment; each++) {
        first += pointCount(setup.attachments[each]);
    }
    return static_cast<v3d::brep::Index>(first);
}

/**
 **/
std::optional<Spot> pointAt(const Setup& setup, v3d::brep::Index part) {
    std::size_t rest = part;
    for (std::size_t each = 0; each < setup.attachments.size(); each++) {
        const std::size_t count = pointCount(setup.attachments[each]);
        if (rest < count) {
            return Spot{ .attachment = each, .point = rest };
        }
        rest -= count;
    }
    return std::nullopt;
}

/**
 **/
std::optional<Grip> handleAt(const Setup& setup, v3d::brep::Index part) {
    const std::optional<Spot> at = pointAt(setup, part / HANDLES);
    if (!at || !std::holds_alternative<Path>(setup.attachments[at->attachment].shape)) {
        return std::nullopt;
    }
    return Grip{ .at = *at, .side = (part % HANDLES) == 0 ? v3d::curve::Side::Left : v3d::curve::Side::Right };
}

/**
 **/
bool sameNumbers(const Setup& one, const Setup& other) {
    const auto numbered = [](const Setup& setup) {
        std::vector<std::pair<std::int64_t, std::size_t>> counts;
        for (const Attachment& each : setup.attachments) {
            if (const std::size_t count = pointCount(each); count > 0) {
                counts.emplace_back(each.id, count);
            }
        }
        return counts;
    };
    return numbered(one) == numbered(other);
}

/**
 **/
glm::vec2 controlOf(const Attachment& attachment, std::size_t control) {
    if (const boost::shared_ptr<v3d::brep::BRep> geometry = attachment.geometry()) {
        return { geometry->vertex(static_cast<v3d::brep::Index>(control))->point() };
    }
    if (const auto* const path = std::get_if<Path>(&attachment.shape)) {
        const v3d::curve::BezierPoint& point = std::get<v3d::curve::Bezier>(path->curve.shape).points[control / Path::CONTROLS];
        const std::size_t which = control % Path::CONTROLS;
        if (which == MIDDLE) {
            return { point.position };
        }
        return { which == 0 ? point.left : point.right };
    }
    return std::get<Point>(attachment.shape).translation;
}

/**
 **/
void movePoints(Attachment* attachment, const std::set<std::size_t>& points, const Moved& moved) {
    if (const boost::shared_ptr<v3d::brep::BRep> geometry = attachment->geometry()) {
        attachment->geometry(reshaped(*geometry, points, moved));
    } else if (auto* const path = std::get_if<Path>(&attachment->shape)) {
        v3d::curve::Bezier& bezier = std::get<v3d::curve::Bezier>(path->curve.shape);
        for (const std::size_t each : points) {
            v3d::curve::BezierPoint& point = bezier.points[each];
            const std::size_t control = each * Path::CONTROLS;
            point.left = landed(moved, control, point.left);
            point.position = landed(moved, control + MIDDLE, point.position);
            point.right = landed(moved, control + MIDDLE + 1, point.right);
        }
        v3d::curve::settle(&bezier, path->curve.closed);
    } else if (auto* const point = std::get_if<Point>(&attachment->shape); point != nullptr && !points.empty()) {
        carry(point, moved);
    }
}

/**
 **/
void moveHandle(Attachment* attachment, std::size_t point, v3d::curve::Side side, const Moved& moved) {
    if (auto* const path = std::get_if<Path>(&attachment->shape)) {
        v3d::curve::Bezier& bezier = std::get<v3d::curve::Bezier>(path->curve.shape);
        const std::size_t control = (point * Path::CONTROLS) + (side == v3d::curve::Side::Left ? 0 : MIDDLE + 1);
        const glm::vec3 from = side == v3d::curve::Side::Left ? bezier.points[point].left : bezier.points[point].right;
        v3d::curve::moveHandle(&bezier, point, side, landed(moved, control, from));
        v3d::curve::settle(&bezier, path->curve.closed);
    }
}

/**
 **/
void moveAll(Attachment* attachment, const Moved& moved) {
    const boost::shared_ptr<v3d::brep::BRep> geometry = attachment->geometry();
    std::set<std::size_t> points;
    for (std::size_t each = 0; each < (geometry ? geometry->vertexCount() : pointCount(*attachment)); each++) {
        points.insert(points.end(), each);
    }
    movePoints(attachment, points, moved);
}

};  // namespace v3d::editor::scene::item::flat::outline
