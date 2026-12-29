/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WireframeVisitor.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/curve/Nurbs.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/geometry/AABBox.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/CurveHandle.h>
#include <vertical3d/src/scene/item/CurveParts.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/view/bone/Figure.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Glyphs.h"
#include "ViewPort.h"

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>

namespace v3d::editor::view {

namespace {

/**
 * The values of an attribute on edges, or null when the mesh has no such attribute of the type.
 **/
template <typename T>
const std::vector<T>* onEdges(const v3d::brep::BRep& mesh, std::string_view name) {
    const v3d::brep::Layer* layer = mesh.attributes().find(name);
    if (layer == nullptr || layer->domain != v3d::brep::Domain::Edge) {
        return nullptr;
    }
    return std::get_if<std::vector<T>>(&layer->values);
}

};  // namespace

/**
 **/
float WireframeVisitor::markerSize(const glm::vec3& extent, float scale) {
    const float size = std::max(std::max(extent.x, extent.y), extent.z) * scale;
    return size > 0.0F ? size : scale;
}

/**
 **/
glm::vec4 WireframeVisitor::Marks::colour(v3d::brep::Index edge, const glm::vec4& otherwise) const {
    if (creases != nullptr && edge < creases->size() && (*creases)[edge] > 0.0F) {
        return crease;
    }
    if (sharp != nullptr && edge < sharp->size() && (*sharp)[edge]) {
        return WireframeVisitor::sharp;
    }
    return otherwise;
}

/**
 **/
WireframeVisitor::WireframeVisitor(v3d::render::realtime::canvas::Line* canvas) :
    WireframeVisitor(canvas, ViewPort::Visible{}) {
}

/**
 **/
WireframeVisitor::WireframeVisitor(v3d::render::realtime::canvas::Line* canvas, const ViewPort::Visible& visible,
    const scene::item::Components* components, v3d::render::realtime::canvas::Line* over, const glm::mat4& nearer) :
    canvas_(canvas),
    over_(over == nullptr ? canvas : over),
    visible_(visible),
    components_(components),
    nearer_(nearer),
    wire_(wire),
    glyph_(glyph),
    object_(object),
    component_(component) {
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed, const scene::evaluation::Shape& shape) {
    if (canvas_ == nullptr || !item || !visible_.item(*item)) {
        return;
    }

    const glm::vec4& base = item->selected() ? object_ : wire_;
    const auto placedOn = [&placed](v3d::render::realtime::canvas::Line* canvas, const auto& draw) {
        canvas->push();
        canvas->transform(placed.world);
        draw(canvas);
        canvas->pop();
    };

    const bool picked = (visible_.parts && item->selected()) || (components_ != nullptr && components_->any(item->id()));
    if (!shape.deformed() || !picked) {
        placedOn(canvas_, [&](v3d::render::realtime::canvas::Line* canvas) {
            edges(canvas, *shape.geometry, base, item.get());
            markers(canvas, item->id(), *shape.geometry);
        });
        return;
    }
    placedOn(canvas_, [&](v3d::render::realtime::canvas::Line* canvas) { edges(canvas, *shape.geometry, wire_, nullptr); });
    placedOn(over_, [&](v3d::render::realtime::canvas::Line* canvas) {
        edges(canvas, *item->geometry(), base, item.get());
        markers(canvas, item->id(), *item->geometry());
    });
}

/**
 **/
void WireframeVisitor::edges(v3d::render::realtime::canvas::Line* canvas, const v3d::brep::BRep& mesh, const glm::vec4& base, const scene::item::Mesh* item) const {
    const std::size_t faces = mesh.faceCount();
    // a selected face is drawn as its boundary, there being no filled primitive to shade it
    // with. An edge is drawn once, by one of its two halves, so it is highlighted when the face
    // on either side of it is selected
    const Marks marks = visible_.marked && item != nullptr ? Marks{ .sharp = onEdges<bool>(mesh, v3d::brep::Attributes::SHARP),
        .creases = onEdges<float>(mesh, v3d::brep::Attributes::EDGE_CREASE) } : Marks{};

    const scene::item::Components* components = item == nullptr ? nullptr : components_;
    const unsigned int id = item == nullptr ? 0 : item->id();
    const auto faceSelected = [components, &mesh, id](v3d::brep::Index edge) {
        const v3d::brep::HalfEdge* half = mesh.edge(edge);
        return half != nullptr && components != nullptr && components->selected(id, scene::item::Component::Face, half->face());
    };

    for (v3d::brep::Index number = 0; number < faces; number++) {
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, number);
        if (loop.size() < 2) {
            continue;
        }

        for (std::size_t entry = 0; entry < loop.size(); entry++) {
            const v3d::brep::Index current = loop[entry];
            if (!v3d::brep::ownsEdge(mesh, current)) {
                continue;
            }

            const std::optional<v3d::brep::Segment> segment = v3d::brep::loopSegment(mesh, loop, entry);
            if (!segment) {
                continue;
            }
            const glm::vec3& from = segment->from;
            const glm::vec3& to = segment->to;

            const v3d::brep::Index pair = mesh.edge(current)->pair();
            const bool selected = faceSelected(current) || (pair != v3d::brep::INVALID_ID && faceSelected(pair)) ||
                (components != nullptr && components->edge(id, mesh, current));
            canvas->line(from, to, selected ? component_ : marks.colour(mesh.edge(current)->fullEdge(), base));
        }
    }
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) {
    if (canvas_ == nullptr || !camera || !visible_.item(*camera)) {
        return;
    }
    canvas_->push();
    canvas_->transform(glyphPlacement(placed.world));
    drawCamera(lens, camera->selected() ? object_ : glyph_, canvas_);
    canvas_->pop();
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) {
    if (canvas_ == nullptr || !light || !visible_.item(*light)) {
        return;
    }
    canvas_->push();
    canvas_->transform(glyphPlacement(placed.world));
    drawLight(emission, light->selected() ? object_ : glyph_, canvas_);
    canvas_->pop();
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) {
    if (canvas_ == nullptr || !group || !visible_.item(*group)) {
        return;
    }
    canvas_->push();
    canvas_->transform(glyphPlacement(placed.world));
    drawGroup(group->selected() ? object_ : glyph_, canvas_);
    canvas_->pop();
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) {
    if (canvas_ == nullptr || !figure || !visible_.item(*figure)) {
        return;
    }
    canvas_->push();
    canvas_->transform(nearer_ * glyphPlacement(placed.world));
    drawGroup(figure->selected() ? object_ : glyph_, canvas_);
    canvas_->pop();
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) {
    if (canvas_ == nullptr || !joint || !visible_.item(*joint)) {
        return;
    }
    joints_.enter(joint->id(), placed.world, joint->tip());
}

/**
 **/
void WireframeVisitor::leave(const boost::shared_ptr<scene::item::Item>& item) {
    if (const std::optional<bone::Figure> figure = joints_.leave(item->id())) {
        v3d::render::realtime::canvas::Line* const canvas = visible_.jointsInFront ? over_ : canvas_;
        canvas->push();
        if (!visible_.jointsInFront && item->kind() == scene::item::Item::Kind::Joint2D) {
            canvas->transform(nearer_);
        }
        bone::draw(*figure, item->selected() ? object_ : glyph_, canvas);
        canvas->pop();
    }
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) {
    if (canvas_ == nullptr || !curve || !visible_.item(*curve)) {
        return;
    }
    canvas_->push();
    canvas_->transform(placed.world);
    drawCurves(*curve->geometry(), curve->selected() ? object_ : wire_, canvas_);
    if (visible_.controls && curve->selected()) {
        controls(*curve);
    }
    canvas_->pop();
}

/**
 **/
void WireframeVisitor::controls(const scene::item::Curve& item) {
    const v3d::curve::Curves& curves = *item.geometry();
    const std::vector<std::pair<v3d::brep::Index, glm::vec3>> points = scene::item::controlPoints(curves);
    if (points.empty()) {
        return;
    }
    const std::vector<std::pair<v3d::brep::Index, glm::vec3>> handles =
        visible_.handles ? scene::item::handlePoints(curves) : std::vector<std::pair<v3d::brep::Index, glm::vec3>>{};

    glm::vec3 low = points.front().second;
    glm::vec3 high = low;
    for (const auto& [part, point] : points) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    const float size = markerSize(high - low, controlScale);
    const glm::vec3 corner(size, size, size);
    const unsigned int id = item.id();
    const auto selected = [this, id](scene::item::Component kind, v3d::brep::Index part) {
        return components_ != nullptr && components_->selected(id, kind, part);
    };

    for (const auto& [part, point] : points) {
        canvas_->box(point - corner, point + corner, selected(scene::item::Component::Vertex, part) ? component_ : wire_);
    }

    // a NURBS curve does not pass through its points, so the hull between them shows how they
    // pull on it
    for (std::size_t index = 0; index < curves.size(); index++) {
        const v3d::curve::Curve& curve = curves.curve(index);
        const auto* nurbs = std::get_if<v3d::curve::Nurbs>(&curve.shape);
        if (nurbs == nullptr) {
            continue;
        }
        for (std::size_t each = 0; each + 1 < nurbs->points.size(); each++) {
            canvas_->line(nurbs->points[each], nurbs->points[each + 1], glyph_);
        }
        if (curve.closed && nurbs->points.size() > 2) {
            canvas_->line(nurbs->points.back(), nurbs->points.front(), glyph_);
        }
    }

    // handlePoints() gives the left and right handle of each point in turn, so a handle's point
    // is the control point its part number names
    for (const auto& [part, handle] : handles) {
        const std::optional<scene::item::CurveHandle> at = scene::item::handleAt(curves, part);
        if (!at) {
            continue;
        }
        const glm::vec3 point = scene::item::controlPoint(curves.curve(at->at.curve), at->at.point);
        const glm::vec4& colour = selected(scene::item::Component::Handle, part) ? component_ : glyph_;
        canvas_->line(point, handle, colour);
        canvas_->box(handle - corner, handle + corner, colour);
    }
}

/**
 **/
void WireframeVisitor::visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed,
    const scene::item::lattice::Cage& cage) {
    if (canvas_ == nullptr || !lattice || !visible_.item(*lattice)) {
        return;
    }
    canvas_->push();
    canvas_->transform(placed.world);
    drawLattice(cage, lattice->selected() ? object_ : glyph_, canvas_);
    canvas_->pop();
    if (visible_.controls && lattice->selected()) {
        controls(lattice->id(), placed.world, cage);
    }
}

/**
 **/
void WireframeVisitor::controls(unsigned int item, const glm::mat4& world, const scene::item::lattice::Cage& cage) {
    std::vector<glm::vec3> points;
    points.reserve(cage.size());
    for (std::size_t point = 0; point < cage.size(); point++) {
        points.emplace_back(world * glm::vec4(cage.position(point), 1.0F));
    }
    glm::vec3 low = points.front();
    glm::vec3 high = low;
    for (const glm::vec3& point : points) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    const glm::vec3 corner(markerSize(high - low, controlScale));
    for (std::size_t point = 0; point < points.size(); point++) {
        const bool selected = components_ != nullptr &&
            components_->selected(item, scene::item::Component::Vertex, static_cast<v3d::brep::Index>(point));
        canvas_->box(points[point] - corner, points[point] + corner, selected ? component_ : wire_);
    }
}

/**
 **/
void WireframeVisitor::markers(v3d::render::realtime::canvas::Line* canvas, unsigned int item, const v3d::brep::BRep& mesh) const {
    const std::size_t count = mesh.vertexCount();
    if (count == 0 || components_ == nullptr || !components_->any(item)) {
        return;
    }

    // a flat or degenerate mesh still gets a marker that can be seen
    const v3d::type::geometry::AABBox bound = mesh.bound();
    const float size = markerSize(bound.max() - bound.min(), markerScale);

    const glm::vec3 corner(size, size, size);
    for (const v3d::brep::Index index : components_->of(item, scene::item::Component::Vertex)) {
        const v3d::brep::Vertex* vertex = mesh.vertex(index);
        if (vertex == nullptr) {
            continue;
        }
        const glm::vec3 point = vertex->point();
        canvas->box(point - corner, point + corner, component_);
    }
}

};  // namespace v3d::editor::view
