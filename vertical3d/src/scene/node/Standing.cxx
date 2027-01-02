/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Standing.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/Solved.h>

#include <vector>

namespace v3d::editor::scene::node {

/**
 **/
Standing::Standing(const std::vector<Stand>& stands) :
    Solver(constraintOf(stands)),
    stands_(stands) {
}

/**
 **/
void Standing::solve(const v3d::animation::constraint::Values& /*values*/, const v3d::animation::constraint::Subject& /*subject*/,
    v3d::animation::Solved* pose) const {
    for (const Stand& each : stands_) {
        pose->place(each.joint, pose->above(each.joint) * each.local);
    }
}

/**
 **/
v3d::animation::constraint::Constraint Standing::constraintOf(const std::vector<Stand>& stands) {
    v3d::animation::constraint::Constraint made;
    for (const Stand& each : stands) {
        made.writes.push_back(each.joint);
    }
    return made;
}

};  // namespace v3d::editor::scene::node
