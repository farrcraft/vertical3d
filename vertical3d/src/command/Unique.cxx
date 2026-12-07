/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Unique.h"

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Unique::Unique(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) {
    const auto given = [&items](const boost::shared_ptr<scene::item::Mesh>& mesh) { return std::ranges::find(items, mesh) != items.end(); };
    for (const boost::shared_ptr<scene::item::Item>& item : scene->items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (!mesh || !given(mesh)) {
            continue;
        }
        const scene::Meshes sharing = scene->sharing(mesh->geometry().get());
        // the first of the items that show it keeps the geometry when each of them is given
        const bool keeps = std::ranges::all_of(sharing, given) && sharing.front() == mesh;
        if (sharing.size() > 1 && !keeps) {
            entries_.push_back({ .mesh = mesh, .before = mesh->geometry(), .after = boost::make_shared<v3d::brep::BRep>(*mesh->geometry()) });
        }
    }
}

/**
 **/
void Unique::undo() {
    for (const Entry& entry : entries_) {
        entry.mesh->geometry(entry.before);
    }
}

/**
 **/
void Unique::redo() {
    for (const Entry& entry : entries_) {
        entry.mesh->geometry(entry.after);
    }
}

/**
 **/
std::string Unique::name() const {
    return "make unique";
}

/**
 **/
bool Unique::empty() const noexcept {
    return entries_.empty();
}

/**
 **/
std::size_t Unique::size() const noexcept {
    return entries_.size();
}

};  // namespace v3d::editor::command
