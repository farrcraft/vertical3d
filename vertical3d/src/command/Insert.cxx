/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Insert.h"

#include <vertical3d/src/command/constraint/Held.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Insert::Insert(const boost::shared_ptr<scene::Scene>& scene, const std::vector<Entry>& entries, const scene::Items& selection,
    const std::string& name, const Others& others) :
    scene_(scene),
    entries_(entries),
    selection_(selection),
    name_(name),
    others_(others) {
}

/**
 **/
Insert::Insert(const boost::shared_ptr<scene::Scene>& scene, const std::vector<Entry>& entries, const scene::Items& selection,
    const std::string& name) :
    Insert(scene, entries, selection, name, Others()) {
}

/**
 **/
void Insert::redo() {
    scene_->deselect();
    for (const Entry& entry : entries_) {
        scene_->add(entry.item);
        if (entry.parent) {
            scene_->parent(entry.item->id(), entry.parent->id());
        }
        if (const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(entry.item)) {
            for (const scene::RigName& name : scene::settle({ .joining = { joint }, .there = scene::figureOf(*scene_, joint) })) {
                name.joint->givenName(name.after);
            }
        }
    }
    // the items hold the constraints' numbers from here, which their curves drive
    if (others_.constraints) {
        constraint::Held::give(scene_.get(), *others_.constraints);
    }
    for (const Entry& entry : entries_) {
        for (const auto& [path, curve] : entry.curves) {
            scene_->curve(entry.item->id(), path, curve);
        }
    }
    for (const figure::Held& each : others_.figures) {
        figure::give(scene_.get(), *each.figure, each.after);
    }
    for (const boost::shared_ptr<scene::item::Item>& item : selection_) {
        item->selected(true);
    }
}

/**
 **/
void Insert::undo() {
    // the constraints that pose the items go with them
    for (const figure::Held& each : others_.figures) {
        figure::give(scene_.get(), *each.figure, each.before);
    }
    // an item takes those beneath it along, so some are gone by their turn
    for (const Entry& entry : entries_) {
        entry.item->selected(false);
        scene_->remove(entry.item->id());
    }
}

/**
 **/
std::string Insert::name() const {
    return name_;
}

};  // namespace v3d::editor::command
