/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Canvas.h"

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Surface.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/command/figure/mesh/Joined.h>
#include <vertical3d/src/command/figure/mesh/Seam.h>
#include <vertical3d/src/scene/figure/mesh/Bending.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::weight {

namespace {

namespace flat = scene::item::flat;
using v3d::brep::Index;
using Triangle = std::array<Index, 3>;

/**
 * How near a corner of a triangle a point is that is joined to the corner, as a share of the
 * longest side of the triangle.
 **/
constexpr float AT_CORNER = 1.0e-3F;

glm::vec3 moved(const glm::mat3& by, const glm::vec3& point) {
    return { glm::vec2(by * glm::vec3(glm::vec2(point), 1.0F)), 0.0F };
}

/**
 * Twice the area of a triangle of the plane, which is below zero for one that turns clockwise.
 **/
float area(const glm::vec3& one, const glm::vec3& two, const glm::vec3& three) {
    return ((two.x - one.x) * (three.y - one.y)) - ((two.y - one.y) * (three.x - one.x));
}

/**
 * How far inside a triangle a point is: the least of its three shares, which is below zero outside.
 * A triangle with no area has nothing inside it.
 **/
float depth(const std::vector<glm::vec3>& points, const Triangle& triangle, const glm::vec3& point) {
    const glm::vec3& one = points[triangle[0]];
    const glm::vec3& two = points[triangle[1]];
    const glm::vec3& three = points[triangle[2]];
    const float whole = area(one, two, three);
    if (whole == 0.0F) {
        return std::numeric_limits<float>::lowest();
    }
    return std::min({ area(point, two, three) / whole, area(one, point, three) / whole, area(one, two, point) / whole });
}

/**
 * A mesh of some triangles, each with corners of its own choosing. More than two can share an edge,
 * so it is for a brush to follow and not to be edited.
 **/
boost::shared_ptr<v3d::brep::BRep> surfaceOf(const std::vector<glm::vec3>& points, const std::vector<Triangle>& triangles) {
    const boost::shared_ptr<v3d::brep::BRep> made = boost::make_shared<v3d::brep::BRep>();
    for (const glm::vec3& point : points) {
        made->addVertex(v3d::brep::Vertex(point));
    }
    for (const Triangle& triangle : triangles) {
        const auto face = static_cast<Index>(made->faceCount());
        const auto first = static_cast<Index>(made->edgeCount());
        // a face runs clockwise seen from outside, and the triangles run the other way
        for (std::size_t corner = 0; corner < triangle.size(); corner++) {
            v3d::brep::HalfEdge edge(triangle[triangle.size() - 1 - corner]);
            edge.face(face);
            edge.next(first + static_cast<Index>((corner + 1) % triangle.size()));
            made->addEdge(edge);
        }
        made->addFace(v3d::brep::Face(glm::vec3(0.0F, 0.0F, 1.0F), first));
    }
    return made;
}

/**
 * Another corner of a triangle that a point is a corner of, or nothing for a point of none.
 **/
std::optional<Index> beside(const std::vector<Triangle>& triangles, Index point) {
    for (const Triangle& triangle : triangles) {
        for (std::size_t corner = 0; corner < triangle.size(); corner++) {
            const Index next = triangle[(corner + 1) % triangle.size()];
            if (triangle[corner] == point && next != point) {
                return next;
            }
        }
    }
    return std::nullopt;
}

};  // namespace

/**
 **/
Canvas::Canvas(const flat::Setup& setup, std::int64_t painted, const std::set<std::int64_t>& shown) {
    const std::vector<figure::mesh::Joined> meshes = figure::mesh::joined(setup, painted);
    for (const figure::mesh::Joined& each : meshes) {
        if (each.attachment != painted && !shown.contains(each.attachment)) {
            continue;
        }
        painted_ = each.attachment == painted ? pieces_.size() : painted_;
        Piece piece{ .attachment = each.attachment, .first = size_, .geometry = setup.attachment(each.attachment)->geometry(), .to = each.to };
        for (const figure::mesh::Seam& seam : each.seams) {
            piece.holders.resize(piece.geometry->vertexCount(), 0);
            for (const Index point : seam.held) {
                piece.holders[point] = seam.source;
            }
        }
        size_ += piece.geometry->vertexCount();
        pieces_.push_back(piece);
    }
    if (pieces_.size() > 1) {
        cover(meshes);
    }
}

/**
 **/
void Canvas::cover(const std::vector<figure::mesh::Joined>& meshes) {
    std::vector<std::size_t> starts;
    for (const Piece& piece : pieces_) {
        for (Index point = 0; point < piece.geometry->vertexCount(); point++) {
            points_.push_back(moved(piece.to, piece.geometry->vertex(point)->point()));
        }
        starts.push_back(triangles_.size());
        const auto first = static_cast<Index>(piece.first);
        for (Index face = 0; face < piece.geometry->faceCount(); face++) {
            for (const Triangle& triangle : v3d::brep::triangulateFace(*piece.geometry, face)) {
                triangles_.push_back({ first + triangle[0], first + triangle[1], first + triangle[2] });
            }
        }
    }
    const auto placeOf = [this](std::int64_t id) { return static_cast<std::size_t>(std::ranges::find(pieces_, id, &Piece::attachment) - pieces_.begin()); };
    for (const figure::mesh::Joined& each : meshes) {
        for (const figure::mesh::Seam& seam : each.seams) {
            const std::size_t taker = placeOf(each.attachment);
            const std::size_t source = placeOf(seam.source);
            if (taker < pieces_.size() && source < pieces_.size()) {
                join(starts, taker, source, seam.held);
            }
        }
    }
}

/**
 **/
void Canvas::join(const std::vector<std::size_t>& starts, std::size_t taker, std::size_t source, const std::vector<Index>& held) {
    const v3d::brep::Surface surface(*pieces_[source].geometry);
    if (held.empty() || surface.empty()) {
        return;
    }
    const std::vector<bool> every(surface.triangles().size(), true);
    const glm::mat3 back = flat::undone(pieces_[source].to);
    const auto first = static_cast<Index>(pieces_[source].first);
    // what each triangle of the source has been cut into
    std::map<std::size_t, std::vector<std::size_t>> cuts;
    // a triangle whose corners are two points has no area, and joins the edges that have them
    const auto link = [this](Index twice, Index once) { triangles_.push_back({ twice, twice, once }); };
    for (const Index point : held) {
        const Index own = static_cast<Index>(pieces_[taker].first) + point;
        const std::optional<Index> next = beside(triangles_, own);
        const auto place = surface.nearest(moved(back, points_[own]), std::sqrt(std::numeric_limits<float>::max()), every);
        if (!next || !place) {
            continue;
        }
        link(own, *next);
        const Triangle& corners = surface.triangles()[place->triangle];
        const auto corner = [&](std::size_t at) { return surface.positions()[corners[at % corners.size()]]; };
        const auto nearest = std::ranges::min_element(corners, {}, [&](Index each) { return glm::distance(surface.positions()[each], place->point); });
        const float side = std::max({ glm::distance(corner(0), corner(1)), glm::distance(corner(1), corner(2)), glm::distance(corner(2), corner(0)) });
        if (glm::distance(surface.positions()[*nearest], place->point) <= AT_CORNER * side) {
            const Index met = first + *nearest;
            const Index along = first + corners[(static_cast<std::size_t>(nearest - corners.begin()) + 1) % corners.size()];
            link(met, along);
            link(met, own);
            link(own, met);
            continue;
        }
        std::vector<std::size_t>& cut = cuts.try_emplace(place->triangle, std::vector<std::size_t>{ starts[source] + place->triangle }).first->second;
        const std::size_t around = *std::ranges::max_element(cut, {}, [&](std::size_t each) { return depth(points_, triangles_[each], points_[own]); });
        const Triangle was = triangles_[around];
        triangles_[around] = { was[0], was[1], own };
        for (const Triangle& made : { Triangle{ was[1], was[2], own }, Triangle{ was[2], was[0], own } }) {
            cut.push_back(triangles_.size());
            triangles_.push_back(made);
        }
        link(own, was[0]);
    }
}

/**
 **/
const std::vector<Canvas::Piece>& Canvas::pieces() const noexcept {
    return pieces_;
}

/**
 **/
const Canvas::Piece& Canvas::painted() const {
    return pieces_[painted_];
}

/**
 **/
std::size_t Canvas::size() const noexcept {
    return size_;
}

/**
 **/
bool Canvas::free(const std::vector<float>& shares) const {
    return std::ranges::any_of(pieces_, [&shares](const Piece& piece) {
        for (std::size_t point = 0; point < piece.geometry->vertexCount(); point++) {
            if (shares[piece.first + point] > 0.0F && (piece.holders.empty() || piece.holders[point] == 0)) {
                return true;
            }
        }
        return false;
    });
}

/**
 **/
boost::shared_ptr<const v3d::brep::BRep> Canvas::modelled() const {
    return pieces_.size() == 1 ? pieces_.front().geometry : surfaceOf(points_, triangles_);
}

/**
 **/
boost::shared_ptr<const v3d::brep::BRep> Canvas::at(const Places& places) const {
    if (pieces_.size() == 1) {
        return scene::figure::mesh::moved(*pieces_.front().geometry, places);
    }
    std::vector<glm::vec3> points = points_;
    for (std::size_t point = 0; point < points.size() && point < places.size(); point++) {
        points[point] = places[point].value_or(points[point]);
    }
    return surfaceOf(points, triangles_);
}

};  // namespace v3d::editor::command::weight
