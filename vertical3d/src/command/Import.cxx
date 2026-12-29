/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Import.h"

#include <api/material/Material.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_set>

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
    }
    if (!deformed_) {
        deform();
        deformed_ = true;
    }
    for (std::size_t index = 0; index < imported_.items.size(); index++) {
        for (const auto& [path, curve] : imported_.curves[index]) {
            scene_->curve(imported_.items[index]->id(), path, curve);
        }
    }
}

/**
 **/
std::int64_t Import::take() {
    const std::int64_t id = scene_->nextDocumentId();
    scene_->nextDocumentId(id + 1);
    return id;
}

/**
 **/
void Import::deform() {
    // by the item's place in the import
    std::map<std::size_t, scene::deform::Stack> stacks;
    for (const scene::exchange::Import::Shape& shape : imported_.shapes) {
        for (const scene::exchange::Import::Blend& blend : shape.blends) {
            const std::int64_t id = take();
            stacks[shape.item].add({ .id = id, .name = blend.target, .kind = scene_->kinds().named(scene::deform::Blend::NAME),
                .numbers = { { scene::deform::Blend::WEIGHT, blend.weight } }, .target = blend.target });
            if (!blend.curve.empty()) {
                imported_.curves[shape.item].emplace(scene::deform::Stack::path(id, scene::deform::Blend::WEIGHT), blend.curve);
            }
        }
    }
    for (const scene::exchange::Import::Skin& skin : imported_.skins) {
        scene::deform::Skinning skinning = skin.skinning;
        for (std::size_t bind = 0; bind < skinning.binds.size(); bind++) {
            skinning.binds[bind].joint = imported_.items[skin.joints[bind]]->documentId();
        }
        scene::deform::Stack& stack = stacks[skin.item];
        std::unordered_set<std::string> taken;
        for (const scene::deform::Deformer& each : stack.deformers()) {
            taken.insert(each.name);
        }
        stack.add({ .id = take(), .name = scene::Scene::unused("Skin", taken), .kind = scene_->kinds().named("skin"), .skinning = skinning });
    }
    for (const auto& [item, stack] : stacks) {
        scene_->deformers(imported_.items[item]->id(), stack);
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
