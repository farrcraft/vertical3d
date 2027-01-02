/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weighable.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::weight {

namespace {

/**
 * Have the binds of a skin, or of a figure's mesh, name the groups they then follow, and take out
 * those that follow none.
 **/
template <typename Bind>
void regroup(std::vector<Bind>* binds, const Change::Follow& follow) {
    std::vector<Bind> kept;
    kept.reserve(binds->size());
    for (Bind& bind : *binds) {
        if (std::optional<std::string> group = follow(bind.group)) {
            bind.group = std::move(*group);
            kept.push_back(std::move(bind));
        }
    }
    *binds = std::move(kept);
}

};  // namespace

/**
 **/
Change::Change(const Subject& subject, const std::string& name) :
    scene_(subject.scene),
    mesh_(subject.mesh->geometry()),
    name_(name),
    before_({ .groups = mesh_->groups(), .attributes = mesh_->attributes() }) {
}

/**
 **/
Change::Change(const boost::shared_ptr<figure::Change>& part) :
    name_(part->name()),
    said_(part->said()),
    part_(part) {
}

/**
 **/
Change::Made Change::of(const figure::Change::Made& made) {
    return made.transform([](const boost::shared_ptr<figure::Change>& part) { return boost::shared_ptr<Change>(new Change(part)); });
}

/**
 **/
Change::Made Change::ofPart(const figure::Change::Subject& subject, const std::string& name, const Edit& edit, const Follow& follow) {
    namespace flat = scene::item::flat;
    return of(figure::Change::ofRegion(subject, {}, name, [&](figure::Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) ->
        std::expected<void, v3d::type::Failure> {
        if (const auto held = figure::mesh::weighable(draft->setup, *attachment); !held) {
            return std::unexpected(held.error());
        }
        const boost::shared_ptr<v3d::brep::BRep> geometry = boost::make_shared<v3d::brep::BRep>(*attachment->geometry());
        const std::expected<std::string, v3d::type::Failure> done = edit(geometry.get());
        if (!done) {
            return std::unexpected(done.error());
        }
        draft->said = *done;
        if (geometry->groups() != attachment->geometry()->groups() || geometry->attributes() != attachment->geometry()->attributes()) {
            attachment->geometry(geometry);
        }
        if (follow) {
            regroup(&std::get<flat::Mesh>(attachment->shape).binds, follow);
        }
        return {};
    }));
}

/**
 **/
Change::Made Change::make(const Subject& subject, const std::string& name, const Edit& edit, const Follow& follow) {
    if (subject.part) {
        return ofPart(*subject.part, name, edit, follow);
    }
    if (!subject.scene || !subject.mesh) {
        return v3d::type::fail(name + ": a mesh is given");
    }
    boost::shared_ptr<Change> made(new Change(subject, name));
    v3d::brep::BRep copy = *subject.mesh->geometry();
    const std::expected<std::string, v3d::type::Failure> done = edit(&copy);
    if (!done) {
        return v3d::type::fail(name + ": " + done.error().reason);
    }
    made->after_ = { .groups = copy.groups(), .attributes = copy.attributes() };
    if (follow) {
        made->skins_ = skin::edited(subject.scene->sharing(made->mesh_.get()), [&follow](scene::deform::Skinning* skinning) { regroup(&skinning->binds, follow); });
    }
    made->said_ = made->empty() ? name + ": the weights are as they were asked to be already" : *done;
    return made;
}

/**
 **/
std::expected<v3d::brep::Index, v3d::type::Failure> Change::placeOf(const scene::item::Mesh& item, const std::string& group) {
    const std::optional<v3d::brep::Index> place = v3d::brep::weight::groupNamed(*item.geometry(), group);
    if (!place) {
        return v3d::type::fail(item.name() + " has no weight group called " + group);
    }
    return *place;
}

/**
 **/
void Change::put(const Weights& weights) const {
    mesh_->groups() = weights.groups;
    mesh_->attributes() = weights.attributes;
    mesh_->touch();
}

/**
 **/
void Change::undo() {
    if (part_) {
        part_->undo();
        return;
    }
    put(before_);
    for (const skin::Held& each : skins_) {
        skin::give(scene_.get(), *each.mesh, each.before);
    }
}

/**
 **/
void Change::redo() {
    if (part_) {
        part_->redo();
        return;
    }
    put(after_);
    for (const skin::Held& each : skins_) {
        skin::give(scene_.get(), *each.mesh, each.after);
    }
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return part_ ? part_->empty() : before_ == after_ && skins_.empty();
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

/**
 **/
void Change::also(const std::string& more) {
    said_ += more;
}

};  // namespace v3d::editor::command::weight
