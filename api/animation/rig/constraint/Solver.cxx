/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Solver.h"

#include <api/animation/Spring.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>

namespace v3d::animation::rig::constraint {

Solver::Solver(const animation::constraint::Constraint& constraint) :
    constraint_(constraint) {
}

const animation::constraint::Constraint& Solver::constraint() const noexcept {
    return constraint_;
}

void Solver::advance(const animation::constraint::Values& /*values*/, const Subject& /*subject*/, const Spring::Step& /*step*/,
    const Solved& /*pose*/, Spring* /*spring*/) const {
}

};  // namespace v3d::animation::rig::constraint
