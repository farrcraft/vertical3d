/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <expected>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::weight {

/**
 **/
Change::Change(const boost::shared_ptr<v3d::brep::BRep>& mesh, const std::string& name) :
    mesh_(mesh),
    name_(name),
    before_({ .groups = mesh->groups(), .attributes = mesh->attributes() }) {
}

/**
 **/
Change::Made Change::make(const Subject& subject, const std::string& name, const Edit& edit) {
    if (!subject.scene || !subject.mesh) {
        return v3d::type::fail(name + ": a mesh is given");
    }
    boost::shared_ptr<Change> made(new Change(subject.mesh->geometry(), name));
    v3d::brep::BRep copy = *subject.mesh->geometry();
    const std::expected<std::string, v3d::type::Failure> done = edit(&copy);
    if (!done) {
        return v3d::type::fail(name + ": " + done.error().reason);
    }
    made->after_ = { .groups = copy.groups(), .attributes = copy.attributes() };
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
    put(before_);
}

/**
 **/
void Change::redo() {
    put(after_);
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return before_ == after_;
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command::weight
