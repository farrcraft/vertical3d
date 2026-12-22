/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Solver.h"

#include <api/animation/Spring.h>

#include "Constraint.h"
#include "Values.h"

namespace v3d::animation::constraint {

Solver::Solver(const Constraint& constraint) :
    constraint_(constraint) {
}

const Constraint& Solver::constraint() const noexcept {
    return constraint_;
}

void Solver::advance(const Values& /*values*/, const Subject& /*subject*/, const Spring::Step& /*step*/, const Solved& /*pose*/,
    Spring* /*spring*/) const {
}

};  // namespace v3d::animation::constraint
