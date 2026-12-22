/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Constraint.h"
#include "Values.h"

namespace v3d::animation {

class Solved;

};  // namespace v3d::animation

namespace v3d::animation::constraint {

/**
 * A constraint on a skeleton's joints. Each kind of constraint derives from this.
 *
 * Every figure that uses the skeleton shares one, so solving changes nothing but the solved pose.
 **/
class Solver {
 public:
    explicit Solver(const Constraint& constraint);
    virtual ~Solver() = default;

    const Constraint& constraint() const noexcept;

    /**
     * Pose the joints the constraint writes, mixing by its weight over what they hold.
     *
     * animation::solve() calls this only for a constraint that is on, has a weight above 0, and
     * names joints the skeleton has.
     *
     * @param values as many numbers and switches as the constraint has
     * @param pose what the clips and the constraints listed before this one left
     **/
    virtual void solve(const Values& values, Solved* pose) const = 0;

 private:
    Constraint constraint_;
};

};  // namespace v3d::animation::constraint
