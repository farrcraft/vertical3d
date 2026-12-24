/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Import.h"

#include <api/material/Material.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Import::Import(const boost::shared_ptr<scene::Scene>& scene, const scene::exchange::Import& imported, const std::string& file) :
    scene_(scene),
    imported_(imported),
    file_(file) {
}

/**
 **/
void Import::redo() {
    if (!scene_) {
        return;
    }
    for (const v3d::material::Material& material : imported_.materials) {
        scene_->add(material);
    }
    scene_->deselect();
    for (std::size_t index = 0; index < imported_.items.size(); index++) {
        const boost::shared_ptr<scene::item::Item>& item = imported_.items[index];
        scene_->add(item);
        item->selected(!imported_.parents[index]);
        if (imported_.parents[index]) {
            scene_->parent(item->id(), imported_.items[*imported_.parents[index]]->id());
        }
        for (const auto& [path, curve] : imported_.curves[index]) {
            scene_->curve(item->id(), path, curve);
        }
    }
}

/**
 **/
void Import::undo() {
    if (!scene_) {
        return;
    }
    // removing an item at the top removes everything beneath it
    for (std::size_t index = 0; index < imported_.items.size(); index++) {
        if (!imported_.parents[index]) {
            imported_.items[index]->selected(false);
            scene_->remove(imported_.items[index]->id());
        }
    }
    // the items are out of the scene, so each keeps the materials it wears for a redo
    for (const v3d::material::Material& material : imported_.materials) {
        scene_->remove(material.id);
    }
}

/**
 **/
std::string Import::name() const {
    return "import " + file_;
}

};  // namespace v3d::editor::command
