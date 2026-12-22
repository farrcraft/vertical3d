/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Subject.h>

namespace v3d::animation::rig::constraint {

/**
 * A constraint on a rig that does nothing, for a test that reads only what a constraint holds.
 **/
class Idle final : public Solver {
 public:
    using Solver::Solver;

    void solve(const animation::constraint::Values& /* values */, const Subject& /* subject */, Solved* /* pose */) const override {
    }
};

};  // namespace v3d::animation::rig::constraint
