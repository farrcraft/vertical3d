/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parent.h"

#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Transform.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <string>
#include <vector>

#include "Kind.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
const std::string& Parent::name() const noexcept {
    return name_;
}

/**
 **/
const std::string& Parent::title() const noexcept {
    return title_;
}

/**
 **/
const std::vector<Kind::Setting>& Parent::settings() const noexcept {
    return settings_;
}

/**
 **/
boost::shared_ptr<const v3d::animation::constraint::Solver> Parent::solver(const Joined& joined, const Numbers& numbers) const {
    return boost::make_shared<v3d::animation::constraint::Transform>(v3d::animation::constraint::Transform::Settings{
        .joints = joined.joints, .target = joined.target, .weight = numbers.at("weight"), .translation = three(numbers, "weight.translation"),
        .rotation = numbers.at("weight.rotation"), .scale = three(numbers, "weight.scale"),
        .offset = { .translation = three(numbers, "offset.translation"),
            .rotation = scene::fromEuler(three(numbers, "offset.rotation"), item::Item::Order::XYZ), .scale = three(numbers, "offset.scale") } });
}

};  // namespace v3d::editor::scene::constraint
