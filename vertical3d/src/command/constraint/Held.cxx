/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <stdexcept>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::constraint {

/**
 **/
Held::Held(const scene::Scene& scene) :
    list_(scene.constraints()) {
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        if (item->constraints().empty()) {
            continue;
        }
        for (const auto& [path, curve] : scene.curves(item->id())) {
            if (scene::constraint::List::owns(path)) {
                curves_[path] = curve;
            }
        }
    }
}

/**
 **/
const scene::constraint::List& Held::list() const noexcept {
    return list_;
}

/**
 **/
void Held::restore(scene::Scene* scene) const {
    give(scene, list_);
    if (curves_.empty()) {
        return;
    }
    for (const boost::shared_ptr<scene::item::Item>& item : scene->items()) {
        for (const auto& [path, number] : item->constraints()) {
            if (const auto found = curves_.find(path); found != curves_.end()) {
                scene->curve(item->id(), path, found->second);
            }
        }
    }
}

/**
 **/
void Held::give(scene::Scene* scene, const scene::constraint::List& list) {
    if (!scene->constraints(list)) {
        throw std::logic_error("constraints that the scene allows are refused");
    }
}

};  // namespace v3d::editor::command::constraint
