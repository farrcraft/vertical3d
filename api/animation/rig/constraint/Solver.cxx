/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Solver.h"

#include <api/animation/constraint/Constraint.h>

namespace v3d::animation::rig::constraint {

Solver::Solver(const animation::constraint::Constraint& constraint) :
    constraint_(constraint) {
}

const animation::constraint::Constraint& Solver::constraint() const noexcept {
    return constraint_;
}

};  // namespace v3d::animation::rig::constraint
