/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Solver.h"

#include "Constraint.h"

namespace v3d::animation::constraint {

Solver::Solver(const Constraint& constraint) :
    constraint_(constraint) {
}

const Constraint& Solver::constraint() const noexcept {
    return constraint_;
}

};  // namespace v3d::animation::constraint
