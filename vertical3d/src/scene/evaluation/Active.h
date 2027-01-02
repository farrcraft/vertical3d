/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/constraint/Constraint.h>

#include <vector>

namespace v3d::editor::scene::evaluation {

/**
 * A constraint that is on, with every item it names found. It refers to the constraint, which has
 * to outlive it.
 **/
struct Active final {
    const constraint::Constraint* constraint;
    std::vector<unsigned int> posed{};
    std::vector<unsigned int> read{};       /**< the target, and then the pole when it has one **/
};

};  // namespace v3d::editor::scene::evaluation
