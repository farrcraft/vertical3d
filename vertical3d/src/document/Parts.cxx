/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Outcome.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/command/lattice/Held.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/Vertex.h>
#include <vertical3d/src/manipulator/FigurePart.h>
#include <vertical3d/src/manipulator/LatticePart.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include <boost/make_shared.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::document {

Outcome Document::moveParts(scene::item::Component kind, const glm::vec3& offset) {
    selection::SelectMask mask = selection::SelectMask::Vertex;
    switch (kind) {
        case scene::item::Component::Vertex:
            break;
        case scene::item::Component::Edge:
            mask = selection::SelectMask::Edge;
            break;
        case scene::item::Component::Face:
            mask = selection::SelectMask::Face;
            break;
        case scene::item::Component::Handle:
            mask = selection::SelectMask::Handle;
            break;
    }
    manipulator::Target target = manipulator::Target::selected(*scene_, mask);
    if (target.empty()) {
        return v3d::type::fail("move: no parts are selected");
    }
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y) || !std::isfinite(offset.z)) {
        return v3d::type::fail("move: an offset is three finite numbers");
    }
    if (offset == glm::vec3(0.0F)) {
        return Done{ .message = "move: an offset of nothing moves nothing", .undoable = false };
    }
    command::Vertex::Moved moved;
    for (const manipulator::Target::Part& part : target.parts()) {
        moved.meshes.push_back({ .part = part, .before = command::Vertex::Shape::of(part), .after = {} });
    }
    for (const manipulator::Target::CurvePart& part : target.curves()) {
        moved.curves.push_back({ .part = part, .before = command::Vertex::Outline::of(part), .after = {} });
    }
    for (const manipulator::FigurePart& part : target.figures()) {
        moved.figures.push_back({ .scene = scene_, .figure = part.figure, .before = part.figure->setup(), .after = {} });
    }
    for (const manipulator::LatticePart& part : target.lattices()) {
        moved.lattices.push_back(command::lattice::Held::of(part));
    }
    target.offset(offset);
    for (command::Vertex::Change& change : moved.meshes) {
        change.after = command::Vertex::Shape::of(change.part);
    }
    for (command::Vertex::CurveChange& change : moved.curves) {
        change.after = command::Vertex::Outline::of(change.part);
    }
    for (command::Vertex::FigureChange& change : moved.figures) {
        change.after = change.figure->setup();
    }
    for (const manipulator::FigurePart& part : target.figures()) {
        if (!part.refused.empty()) {
            command::Vertex(moved, "move").undo();
            return v3d::type::fail("move: " + part.refused);
        }
        part.reselect(&scene_->components());
    }
    std::vector<command::Keyed::Change> keyed;
    for (std::size_t index = 0; index < moved.lattices.size(); index++) {
        if (const std::optional<command::Keyed::Change> change = moved.lattices[index].finish(target.lattices()[index])) {
            keyed.push_back(*change);
        }
    }
    history_->push(command::Keyed::record(scene_, boost::make_shared<command::Vertex>(moved, "move"), keyed));
    return Done{ .message = "moved the selected parts", .undoable = true };
}

};  // namespace v3d::editor::document
