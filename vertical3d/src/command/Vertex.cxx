/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Vertex.h"

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/lattice/Held.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/scene/item/CurveParts.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>

#include <cmath>
#include <cstddef>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

namespace {

/**
 * How far apart in degrees two directions of a point may be and still be the same one.
 **/
constexpr float TURN = 1e-3F;

};  // namespace

/**
 **/
Vertex::Shape Vertex::Shape::of(const manipulator::Target::Part& part) {
    Shape shape;
    if (!part.mesh) {
        return shape;
    }
    for (const v3d::brep::Index vertex : part.vertices) {
        shape.points.push_back(part.mesh->geometry()->vertex(vertex)->point());
    }
    for (const v3d::brep::Index face : part.faces) {
        shape.normals.push_back(part.mesh->geometry()->face(face)->normal());
    }
    return shape;
}

/**
 **/
void Vertex::Shape::applyTo(const manipulator::Target::Part& part) const {
    if (!part.mesh) {
        return;
    }
    for (std::size_t index = 0; index < part.vertices.size() && index < points.size(); index++) {
        part.mesh->geometry()->vertex(part.vertices[index])->point(points[index]);
    }
    for (std::size_t index = 0; index < part.faces.size() && index < normals.size(); index++) {
        part.mesh->geometry()->face(part.faces[index])->normal(normals[index]);
    }
    // the parts were changed in place, which the mesh does not see for itself
    part.mesh->geometry()->touch();
}

/**
 **/
bool Vertex::Shape::same(const Shape& other) const {
    if (points.size() != other.points.size()) {
        return false;
    }
    for (std::size_t index = 0; index < points.size(); index++) {
        if (glm::distance(points[index], other.points[index]) > tolerance) {
            return false;
        }
    }
    return true;
}

/**
 **/
Vertex::Outline Vertex::Outline::of(const manipulator::Target::CurvePart& part) {
    Outline outline;
    if (!part.curve) {
        return outline;
    }
    const v3d::curve::Curves& geometry = *part.curve->geometry();
    for (std::size_t index = 0; index < geometry.size(); index++) {
        outline.curves.push_back(geometry.curve(index));
    }
    return outline;
}

/**
 **/
void Vertex::Outline::applyTo(const manipulator::Target::CurvePart& part) const {
    if (!part.curve) {
        return;
    }
    v3d::curve::Curves& geometry = *part.curve->geometry();
    for (std::size_t index = 0; index < geometry.size() && index < curves.size(); index++) {
        // every curve stored here was held by the geometry once, so none is refused
        if (geometry.curve(index) != curves[index]) {
            std::ignore = geometry.set(index, curves[index]);
        }
    }
}

/**
 **/
bool Vertex::Outline::same(const Outline& other) const {
    if (curves.size() != other.curves.size()) {
        return false;
    }
    for (std::size_t index = 0; index < curves.size(); index++) {
        if (!sameCurve(curves[index], other.curves[index])) {
            return false;
        }
    }
    return true;
}

/**
 **/
bool Vertex::FigureChange::moved() const {
    for (std::size_t each = 0; each < before.attachments.size(); each++) {
        const scene::item::flat::Attachment& one = before.attachments[each];
        const scene::item::flat::Attachment& other = after.attachments[each];
        if (one == other) {
            continue;
        }
        const auto* const path = std::get_if<scene::item::flat::outline::Path>(&one.shape);
        if (path != nullptr) {
            if (!sameCurve(path->curve, std::get<scene::item::flat::outline::Path>(other.shape).curve)) {
                return true;
            }
            continue;
        }
        for (std::size_t point = 0; point < scene::item::flat::outline::pointCount(one); point++) {
            if (glm::distance(scene::item::flat::outline::controlOf(one, point), scene::item::flat::outline::controlOf(other, point)) > tolerance) {
                return true;
            }
        }
        const auto* const turned = std::get_if<scene::item::flat::outline::Point>(&one.shape);
        if (turned != nullptr && std::abs(turned->rotation - std::get<scene::item::flat::outline::Point>(other.shape).rotation) > TURN) {
            return true;
        }
    }
    return false;
}

/**
 **/
Vertex::Vertex(const Moved& moved, const std::string& mode) :
    moved_(moved),
    mode_(mode) {
}

/**
 **/
void Vertex::undo() {
    for (const Change& change : moved_.meshes) {
        change.before.applyTo(change.part);
    }
    for (const CurveChange& change : moved_.curves) {
        change.before.applyTo(change.part);
    }
    for (const FigureChange& change : moved_.figures) {
        figure::give(change.scene.get(), *change.figure, change.before);
    }
    for (const lattice::Held& change : moved_.lattices) {
        change.lattice->cage(change.before);
    }
}

/**
 **/
void Vertex::redo() {
    for (const Change& change : moved_.meshes) {
        change.after.applyTo(change.part);
    }
    for (const CurveChange& change : moved_.curves) {
        change.after.applyTo(change.part);
    }
    for (const FigureChange& change : moved_.figures) {
        figure::give(change.scene.get(), *change.figure, change.after);
    }
    for (const lattice::Held& change : moved_.lattices) {
        change.lattice->cage(change.after);
    }
}

/**
 **/
std::string Vertex::name() const {
    return mode_;
}

/**
 **/
bool Vertex::sameCurve(const v3d::curve::Curve& one, const v3d::curve::Curve& other) {
    if (one.shape.index() != other.shape.index() || one.closed != other.closed) {
        return false;
    }
    const std::size_t count = scene::item::controlCount(one);
    if (count != scene::item::controlCount(other)) {
        return false;
    }
    for (std::size_t point = 0; point < count; point++) {
        if (glm::distance(scene::item::controlPoint(one, point), scene::item::controlPoint(other, point)) > tolerance) {
            return false;
        }
    }
    const auto* bezier = std::get_if<v3d::curve::Bezier>(&one.shape);
    if (bezier == nullptr) {
        return true;
    }
    const std::vector<v3d::curve::BezierPoint>& others = std::get<v3d::curve::Bezier>(other.shape).points;
    for (std::size_t point = 0; point < count; point++) {
        const v3d::curve::BezierPoint& mine = bezier->points[point];
        const v3d::curve::BezierPoint& theirs = others[point];
        if (mine.leftType != theirs.leftType || mine.rightType != theirs.rightType ||
            glm::distance(mine.left, theirs.left) > tolerance || glm::distance(mine.right, theirs.right) > tolerance) {
            return false;
        }
    }
    return true;
}

};  // namespace v3d::editor::command
