/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Ik.h"

#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Kind.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
const std::string& Ik::name() const noexcept {
    return name_;
}

/**
 **/
const std::string& Ik::title() const noexcept {
    return title_;
}

/**
 **/
const std::vector<Kind::Setting>& Ik::settings() const noexcept {
    return settings_;
}

/**
 **/
bool Ik::chains() const noexcept {
    return true;
}

/**
 **/
bool Ik::poled() const noexcept {
    return true;
}

/**
 **/
boost::shared_ptr<const v3d::animation::constraint::Solver> Ik::solver(const Joined& joined, const Numbers& numbers) const {
    // the engine bends one joint or two exactly, and has another constraint for a longer chain
    constexpr std::size_t PAIR = 2;
    const float weight = numbers.at("weight");
    const float softness = numbers.at("softness");
    if (joined.joints.size() > PAIR) {
        return boost::make_shared<v3d::animation::constraint::ChainIk>(v3d::animation::constraint::ChainIk::Settings{
            .joints = joined.joints, .target = joined.target, .pole = joined.pole, .tip = joined.tip, .weight = weight, .softness = softness });
    }
    return boost::make_shared<v3d::animation::constraint::Ik>(v3d::animation::constraint::Ik::Settings{ .first = joined.joints.front(),
        .second = joined.joints.size() == PAIR ? std::optional<std::uint16_t>(joined.joints.back()) : std::nullopt,
        .target = joined.target, .pole = joined.pole, .tip = joined.tip, .weight = weight, .softness = softness });
}

};  // namespace v3d::editor::scene::constraint
