/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reorder.h"

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <string>

#include "Rekeyed.h"

#include <boost/shared_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

/**
 **/
Reorder::Reorder(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, scene::item::Item::Order order, Keep keep) :
    scene_(scene),
    order_(order) {
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const bool listed = std::ranges::any_of(entries_, [&item](const Entry& entry) { return entry.item == item; });
        if (!item || item->kind() == scene::item::Item::Kind::Joint2D || item->order() == order || listed) {
            continue;
        }
        Entry entry{ .item = item, .before = item->order(), .from = item->rotation(), .to = item->rotation(), .curves = {} };
        if (keep == Keep::Angles) {
            entry.to = scene::fromEuler(scene::eulerNear(entry.from, glm::vec3(0.0F), entry.before), order);
        } else {
            entry.curves = rekeyedRotation(*scene, *item, order, glm::identity<glm::quat>());
        }
        entries_.push_back(entry);
    }
}

/**
 **/
void Reorder::undo() {
    for (const Entry& entry : entries_) {
        for (const Rekeyed& curve : entry.curves) {
            scene_->curve(entry.item->id(), curve.path, curve.before);
        }
        scene_->order(entry.item->id(), entry.before, entry.from);
    }
}

/**
 **/
void Reorder::redo() {
    for (const Entry& entry : entries_) {
        scene_->order(entry.item->id(), order_, entry.to);
        for (const Rekeyed& curve : entry.curves) {
            scene_->curve(entry.item->id(), curve.path, curve.after);
        }
    }
}

/**
 **/
std::string Reorder::name() const {
    return "rotation order";
}

/**
 **/
bool Reorder::empty() const noexcept {
    return entries_.empty();
}

/**
 **/
std::size_t Reorder::size() const noexcept {
    return entries_.size();
}

};  // namespace v3d::editor::command
