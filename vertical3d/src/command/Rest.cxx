/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rest.h"

#include <api/animation/Curve.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Placement.h"
#include "Rekeyed.h"

#include <boost/shared_ptr.hpp>
#include <glm/gtc/quaternion.hpp>

namespace v3d::editor::command {

namespace {

/**
 * A curve with every value multiplied and then moved, and its slopes to match.
 **/
v3d::animation::Curve remade(const v3d::animation::Curve& curve, float factor, float offset) {
    std::vector<v3d::animation::Curve::Key> keys = curve.keys();
    for (v3d::animation::Curve::Key& key : keys) {
        key.value = (key.value * factor) + offset;
        key.in *= factor;
        key.out *= factor;
    }
    return v3d::animation::Curve(keys);
}

};  // namespace

/**
 **/
Rest::Rest(const boost::shared_ptr<scene::Scene>& scene) :
    scene_(scene) {
}

/**
 **/
Rest::Made Rest::take(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, Keep keep) {
    boost::shared_ptr<Rest> made(new Rest(scene));
    const scene::evaluation::Evaluation shown = scene->evaluate();
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const std::optional<scene::Scene::Resting> before = item ? scene->resting(item->id()) : std::nullopt;
        if (!before) {
            return v3d::type::fail("rest: " + (item ? item->name() + " is not a joint, and only a joint has a rest" : "there is no item"));
        }
        const bool listed = std::ranges::any_of(made->entries_, [&item](const Entry& entry) { return entry.item == item->id(); });
        const scene::Pose pose = shown.pose(*item);
        if (listed || same(pose.placement, v3d::type::Transform())) {
            continue;
        }
        const v3d::type::Transform rest = pose.stands();
        if (!scene::item::Bone::valid(rest)) {
            return v3d::type::fail("rest: " + item->name() + " is scaled to zero, which no rest can be");
        }
        Entry entry{ .item = item->id(), .before = *before, .after = { .rest = rest, .placement = {} }, .curves = {} };
        if (keep == Keep::Motion) {
            entry.curves = measured(*scene, *item, before->rest, rest);
        }
        made->entries_.push_back(entry);
    }
    return made;
}

/**
 **/
std::vector<Rekeyed> Rest::measured(const scene::Scene& scene, const scene::item::Item& item, const v3d::type::Transform& before,
    const v3d::type::Transform& after) {
    std::vector<Rekeyed> changed = rekeyedRotation(scene, item, item.order(), glm::inverse(after.rotation) * before.rotation);
    const scene::Curves curves = scene.curves(item.id());
    const char* const axes[3] = { "x", "y", "z" };
    for (int axis = 0; axis < 3; axis++) {
        if (const auto moved = curves.find(std::string("translation.") + axes[axis]); moved != curves.end()) {
            changed.push_back({ .path = moved->first, .before = moved->second,
                .after = remade(moved->second, 1.0F, before.position[axis] - after.position[axis]) });
        }
        if (const auto scaled = curves.find(std::string("scale.") + axes[axis]); scaled != curves.end()) {
            changed.push_back({ .path = scaled->first, .before = scaled->second,
                .after = remade(scaled->second, before.scale[axis] / after.scale[axis], 0.0F) });
        }
    }
    return changed;
}

/**
 **/
void Rest::undo() {
    for (const Entry& entry : entries_) {
        for (const Rekeyed& curve : entry.curves) {
            scene_->curve(entry.item, curve.path, curve.before);
        }
        scene_->rest(entry.item, entry.before);
    }
}

/**
 **/
void Rest::redo() {
    for (const Entry& entry : entries_) {
        for (const Rekeyed& curve : entry.curves) {
            scene_->curve(entry.item, curve.path, curve.after);
        }
        scene_->rest(entry.item, entry.after);
    }
}

/**
 **/
std::string Rest::name() const {
    return "rest";
}

/**
 **/
bool Rest::empty() const noexcept {
    return entries_.empty();
}

/**
 **/
std::size_t Rest::size() const noexcept {
    return entries_.size();
}

};  // namespace v3d::editor::command
