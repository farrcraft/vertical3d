/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reorder.h"

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

namespace {

/**
 * The paths of a rotation's three angles, in the order of the axes.
 **/
constexpr std::array<const char*, 3> ANGLES = { "rotation.x", "rotation.y", "rotation.z" };

};  // namespace

/**
 **/
Reorder::Reorder(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, scene::item::Item::Order order, Keep keep) :
    scene_(scene),
    order_(order) {
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const bool listed = std::ranges::any_of(entries_, [&item](const Entry& entry) { return entry.item == item; });
        if (!item || item->order() == order || listed) {
            continue;
        }
        Entry entry{ .item = item, .before = item->order(), .from = item->rotation(), .to = item->rotation(), .curves = {} };
        if (keep == Keep::Angles) {
            entry.to = scene::fromEuler(scene::eulerNear(entry.from, glm::vec3(0.0F), entry.before), order);
        } else {
            entry.curves = rekeyed(*scene, *item, order);
        }
        entries_.push_back(entry);
    }
}

/**
 **/
std::vector<Reorder::Curve> Reorder::rekeyed(const scene::Scene& scene, const scene::item::Item& item, scene::item::Item::Order order) {
    const scene::Curves curves = scene.curves(item.id());
    std::vector<Curve> changed;
    std::vector<float> frames;
    for (const char* path : ANGLES) {
        const auto found = curves.find(path);
        const v3d::animation::Curve before = found == curves.end() ? v3d::animation::Curve() : found->second;
        changed.push_back({ .path = path, .before = before, .after = before });
        std::ranges::transform(before.keys(), std::back_inserter(frames), &v3d::animation::Curve::Key::frame);
    }
    if (frames.empty()) {
        return {};
    }
    std::ranges::sort(frames);
    const auto repeated = std::ranges::unique(frames, [](float first, float second) { return std::abs(second - first) < v3d::animation::Curve::SAME_FRAME; });
    frames.erase(repeated.begin(), repeated.end());

    glm::vec3 near(0.0F);
    for (const float frame : frames) {
        near = scene::eulerNear(scene.evaluate(frame).pose(item).placement.rotation, near, order);
        for (std::size_t axis = 0; axis < ANGLES.size(); axis++) {
            changed[axis].after.set(frame, near[static_cast<glm::length_t>(axis)]);
        }
    }
    return changed;
}

/**
 **/
void Reorder::undo() {
    for (const Entry& entry : entries_) {
        for (const Curve& curve : entry.curves) {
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
        for (const Curve& curve : entry.curves) {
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
