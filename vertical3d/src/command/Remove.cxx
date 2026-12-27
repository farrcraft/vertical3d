/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Remove.h"

#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Remove::Remove(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) :
    scene_(scene) {
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->uppermost(items)) {
        if (item && scene_->item(item->id()) == item && std::ranges::find(tops_, item) == tops_.end()) {
            tops_.push_back(item);
        }
    }
    std::set<std::int64_t> gone;
    for (std::size_t place = 0; place < scene_->items().size(); place++) {
        const boost::shared_ptr<scene::item::Item>& item = scene_->items()[place];
        const scene::Items above = scene_->ancestors(item->id());
        const auto going = [this](const boost::shared_ptr<scene::item::Item>& each) { return std::ranges::find(tops_, each) != tops_.end(); };
        if (going(item) || std::ranges::any_of(above, going)) {
            gone.insert(item->documentId());
            entries_.push_back({ .item = item, .place = place, .parent = scene_->parent(item->id()), .curves = scene_->curves(item->id()) });
        }
    }
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->items()) {
        const boost::shared_ptr<scene::item::flat::Figure> figure = scene::item::as<scene::item::flat::Figure>(item);
        if (!figure || gone.contains(figure->documentId())) {
            continue;
        }
        figure::Held held{ .figure = figure, .before = figure->setup(), .after = figure->setup() };
        held.after.withoutJoints(gone);
        if (held.after != held.before) {
            figures_.push_back(held);
        }
    }
    scene::Meshes staying;
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (mesh && !gone.contains(mesh->documentId())) {
            staying.push_back(mesh);
        }
    }
    skins_ = skin::edited(staying, [&gone](scene::deform::Skinning* skinning) {
        std::erase_if(skinning->binds, [&gone](const scene::deform::Skinning::Bind& bind) { return gone.contains(bind.joint); });
    });
}

/**
 **/
void Remove::redo() {
    for (const Entry& entry : entries_) {
        entry.item->selected(false);
    }
    // the scene takes the slots out of a figure that stays
    for (const boost::shared_ptr<scene::item::Item>& item : tops_) {
        scene_->remove(item->id());
    }
    for (const skin::Held& each : skins_) {
        skin::give(scene_.get(), *each.mesh, each.after);
    }
}

/**
 **/
void Remove::undo() {
    scene_->deselect();
    for (const Entry& entry : entries_) {
        scene_->add(entry.item, entry.place);
    }
    for (const Entry& entry : entries_) {
        if (entry.parent) {
            scene_->parent(entry.item->id(), entry.parent->id());
        }
        for (const auto& [path, curve] : entry.curves) {
            scene_->curve(entry.item->id(), path, curve);
        }
    }
    for (const figure::Held& each : figures_) {
        figure::give(scene_.get(), *each.figure, each.before);
    }
    for (const skin::Held& each : skins_) {
        skin::give(scene_.get(), *each.mesh, each.before);
    }
    for (const boost::shared_ptr<scene::item::Item>& item : tops_) {
        item->selected(true);
    }
}

/**
 **/
std::string Remove::name() const {
    return "delete";
}

/**
 **/
bool Remove::empty() const noexcept {
    return entries_.empty();
}

/**
 **/
std::size_t Remove::size() const noexcept {
    return entries_.size();
}

/**
 **/
std::size_t Remove::slots() const noexcept {
    std::size_t count = 0;
    for (const figure::Held& each : figures_) {
        count += each.before.slots.size() - each.after.slots.size();
    }
    return count;
}

/**
 **/
std::string Remove::lost() const {
    std::string said;
    for (const figure::Held& each : figures_) {
        said += figure::lost(each);
    }
    std::string bound;
    for (const skin::Held& each : skins_) {
        for (const scene::deform::Deformer& deformer : each.after.deformers()) {
            if (deformer != *each.before.named(deformer.name)) {
                bound += (bound.empty() ? "" : ", ") + deformer.name + " of " + each.mesh->name();
            }
        }
    }
    return said + (bound.empty() ? "" : ". Skins no longer follow a joint that was removed: " + bound);
}

};  // namespace v3d::editor::command
