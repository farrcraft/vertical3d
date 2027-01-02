/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Aim.h"

#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Solver.h>

#include <string>
#include <vector>

#include "Kind.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
const std::string& Aim::name() const noexcept {
    return name_;
}

/**
 **/
const std::string& Aim::title() const noexcept {
    return title_;
}

/**
 **/
const std::vector<Kind::Setting>& Aim::settings() const noexcept {
    return settings_;
}

/**
 **/
bool Aim::single() const noexcept {
    return true;
}

/**
 **/
bool Aim::poled() const noexcept {
    return true;
}

/**
 **/
boost::shared_ptr<const v3d::animation::constraint::Solver> Aim::solver(const Joined& joined, const Numbers& numbers) const {
    // a single joint of the engine's IK turns to point its tip at the target
    return boost::make_shared<v3d::animation::constraint::Ik>(v3d::animation::constraint::Ik::Settings{ .first = joined.joints.front(),
        .target = joined.target, .pole = joined.pole, .side = three(numbers, "up"), .tip = three(numbers, "axis"), .weight = numbers.at("weight") });
}

};  // namespace v3d::editor::scene::constraint
