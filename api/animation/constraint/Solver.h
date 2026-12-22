/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Spring.h>

#include "Constraint.h"
#include "Values.h"

namespace v3d::animation {

class Solved;

};  // namespace v3d::animation

namespace v3d::animation::constraint {

struct Subject;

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
     * @param subject the figure, with its spring for this constraint
     * @param pose what the clips and the constraints listed before this one left
     **/
    virtual void solve(const Values& values, const Subject& subject, Solved* pose) const = 0;

    /**
     * Move the figure's spring on by one step, for a constraint that keeps one. Most keep none, and
     * this does nothing for them.
     *
     * animation::step() calls this before solve(), at any weight. It does so for a constraint that is on
     * and names joints the figure has. Any other has its spring put at
     * rest.
     *
     * @param values as solve() takes them
     * @param subject as solve() takes it, with the spring as the last step left it
     * @param step the step, as the figure sees it
     * @param pose what the clips and the constraints listed before this one left
     * @param spring the figure's own, written to
     **/
    virtual void advance(const Values& values, const Subject& subject, const Spring::Step& step, const Solved& pose, Spring* spring) const;

 private:
    Constraint constraint_;
};

};  // namespace v3d::animation::constraint
