/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <api/animation/constraint/Solver.h>
#include <api/animation/Skeleton.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <ranges>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
Joints::Joints(const Scene& scene) : scene_(scene) {
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        items_.emplace(each->documentId(), each);
    }
}

/**
 **/
std::uint16_t Joints::of(std::int64_t id) {
    const auto found = items_.find(id);
    const Items path = found == items_.end() ? Items() : scene_.ancestors(found->second->id());
    std::int32_t above = -1;
    for (const boost::shared_ptr<item::Item>& each : std::views::reverse(path)) {
        above = place(each->documentId(), above);
    }
    return static_cast<std::uint16_t>(place(id, above));
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - an item's id, then a joint's number
std::int32_t Joints::place(std::int64_t id, std::int32_t above) {
    const auto [joint, added] = numbers_.try_emplace(id, static_cast<std::int32_t>(ids_.size()));
    if (added) {
        ids_.push_back(id);
        skeleton_.joints.emplace_back().parent = above;
    }
    return joint->second;
}

/**
 **/
const std::vector<std::int64_t>& Joints::ids() const noexcept {
    return ids_;
}

/**
 **/
v3d::animation::Skeleton Joints::constrained(const std::vector<boost::shared_ptr<const v3d::animation::constraint::Solver>>& constraints) const {
    v3d::animation::Skeleton made = skeleton_;
    made.constraints = constraints;
    return made;
}

};  // namespace v3d::editor::scene::constraint
