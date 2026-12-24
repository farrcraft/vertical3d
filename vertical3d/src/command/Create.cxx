/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Create.h"

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Create::Create(const boost::shared_ptr<scene::Scene>& scene,
    const boost::shared_ptr<scene::item::Item>& item,
    const std::string& kind, const boost::shared_ptr<scene::item::Item>& parent) :
    scene_(scene),
    item_(item),
    kind_(kind),
    parent_(parent) {
}

/**
 **/
void Create::redo() {
    if (!scene_ || !item_) {
        return;
    }
    // a new item becomes the selection, so the transform tools act on it
    scene_->deselect();
    item_->selected(true);
    scene_->add(item_);
    if (parent_) {
        scene_->parent(item_->id(), parent_->id());
    }
    if (const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(item_)) {
        for (const scene::RigName& name : scene::settle({ .joining = { joint }, .there = scene::figureOf(*scene_, joint) })) {
            name.joint->givenName(name.after);
        }
    }
}

/**
 **/
void Create::undo() {
    if (!scene_ || !item_) {
        return;
    }
    // the item's own flag is cleared as it leaves, and removing it drops its components. Any
    // other selected item stays selected
    item_->selected(false);
    scene_->remove(item_->id());
}

/**
 **/
std::string Create::name() const {
    return "create " + kind_;
}

};  // namespace v3d::editor::command
