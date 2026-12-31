/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MeshEdit.h"

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Aimed.h>
#include <vertical3d/src/view/figure/Meshed.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <optional>
#include <utility>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::tool {

namespace {

namespace mesh = command::figure::mesh;
using view::figure::Aimed;

/**
 * Whether erasing does anything to a place on a mesh.
 **/
bool erasable(const Aimed& at) {
    return at.kind == Aimed::Kind::Point || (at.kind == Aimed::Kind::Edge && at.fixed);
}

};  // namespace

/**
 **/
MeshEdit::MeshEdit(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void MeshEdit::view(const boost::shared_ptr<view::ViewPort>& view) {
    view_ = view;
}

/**
 **/
void MeshEdit::motion(const glm::vec2& position) {
    position_ = position;
}

/**
 **/
void MeshEdit::button(unsigned int button, bool pressed, const glm::vec2& position) {
    // only the primary button edits
    if (button != 1) {
        return;
    }
    position_ = position;
    if (!pressed) {
        if (const std::optional<Aimed> at = held_ ? aimed(position) : std::nullopt) {
            draw(*std::exchange(held_, std::nullopt), *at);
        } else if (std::exchange(held_, std::nullopt)) {
            parts_.refuse("draw mesh: the cursor is not over the mesh");
        }
        return;
    }
    held_.reset();
    if (!takes(position)) {
        return;
    }
    if (!open()) {
        parts_.refuse("edit mesh: select a figure that shows a mesh, or the joint a mesh stands on");
        return;
    }
    if (mode_ == Mode::Erase) {
        erase(position);
        return;
    }
    const std::optional<Aimed> at = aimed(position);
    if (!at) {
        parts_.refuse("draw mesh: the cursor is over no mesh that is open for editing");
        return;
    }
    held_ = Held{ .figure = at->figure, .geometry = at->geometry, .point = at->kind == Aimed::Kind::Point ? std::optional(at->point) : std::nullopt,
        .world = at->world };
}

/**
 **/
void MeshEdit::draw(const Held& held, const Aimed& at) const {
    if (at.kind == Aimed::Kind::Point) {
        if (held.point && *held.point != at.point) {
            parts_.change(mesh::fixEdges(subject(at), { { *held.point, at.point } }));
        } else {
            select(at);
        }
        return;
    }
    const bool edge = at.kind == Aimed::Kind::Edge;
    if (held.point) {
        parts_.change(mesh::drawEdge(subject(at), *held.point, { .inside = at.inside, .edge = edge ? std::optional(at.ends) : std::nullopt, .share = at.share }));
        return;
    }
    parts_.change(edge ? mesh::addPointOnEdge(subject(at), at.ends, at.share) : mesh::addPoints(subject(at), { at.inside }));
}

/**
 **/
void MeshEdit::erase(const glm::vec2& position) const {
    const std::optional<Aimed> at = aimed(position);
    if (!at || !erasable(*at)) {
        parts_.refuse("erase mesh: the cursor is over no point and no fixed edge");
        return;
    }
    parts_.change(at->kind == Aimed::Kind::Point ? mesh::removePoints(subject(*at), { at->point }) : mesh::releaseEdges(subject(*at), { at->ends }));
}

/**
 **/
void MeshEdit::select(const Aimed& at) const {
    scene::item::Components& components = parts_.scene->components();
    components.clear();
    components.replace(at.figure->id(), scene::item::Component::Vertex,
        { scene::item::flat::outline::firstPoint(at.figure->setup(), at.source) + at.point });
}

/**
 **/
command::figure::Change::Subject MeshEdit::subject(const Aimed& at) const {
    return mesh::subjectOf(parts_.scene, at.figure, at.figure->setup().attachments[at.source]);
}

/**
 **/
std::optional<Aimed> MeshEdit::aimed(const glm::vec2& position) const {
    return view_ ? view::figure::aimedAt(parts_.figures->of(*parts_.scene), *view_, position, REACH, held_ ? held_->geometry.get() : nullptr) : std::nullopt;
}

/**
 **/
bool MeshEdit::takes(const glm::vec2& /*position*/) const {
    return mode_ != Mode::None && view_;
}

/**
 **/
bool MeshEdit::dragging() const noexcept {
    return held_.has_value();
}

/**
 **/
void MeshEdit::mode(Mode mode) {
    drop();
    mode_ = mode;
}

/**
 **/
MeshEdit::Mode MeshEdit::mode() const noexcept {
    return mode_;
}

/**
 **/
bool MeshEdit::open() const {
    return std::ranges::any_of(parts_.figures->of(*parts_.scene), [](const view::figure::Posed& posed) { return !view::figure::meshesOf(posed).empty(); });
}

/**
 **/
void MeshEdit::update() {
    mark_.reset();
    if (held_) {
        // an undo while the button is down can take away the mesh the press was on
        const auto shown = [this](const scene::item::flat::Attachment& each) { return each.geometry() == held_->geometry; };
        if (std::ranges::none_of(held_->figure->setup().attachments, shown)) {
            held_.reset();
        }
    }
    const std::optional<Aimed> at = mode_ != Mode::None && position_ ? aimed(*position_) : std::nullopt;
    if (!at || (mode_ == Mode::Erase && !erasable(*at))) {
        return;
    }
    mark_ = Mark{ .place = at->world, .size = at->pixel * MARK };
    if (held_ && held_->point && (at->kind != Aimed::Kind::Point || at->point != *held_->point)) {
        mark_->from = held_->world;
    }
}

/**
 **/
bool MeshEdit::cancel() {
    if (mode_ == Mode::None) {
        return false;
    }
    if (held_) {
        drop();
    } else {
        mode(Mode::None);
    }
    return true;
}

/**
 **/
void MeshEdit::drop() {
    held_.reset();
    mark_.reset();
}

/**
 **/
const std::optional<MeshEdit::Mark>& MeshEdit::mark() const noexcept {
    return mark_;
}

};  // namespace v3d::editor::tool
