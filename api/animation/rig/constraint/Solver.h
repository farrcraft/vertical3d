/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>

namespace v3d::animation::rig {

class Solved;

};  // namespace v3d::animation::rig

/**
 * The constraints on a cut-out rig's joints.
 **/
namespace v3d::animation::rig::constraint {

struct Subject;

/**
 * A constraint on a rig's joints. Each kind of constraint derives from this.
 *
 * Every figure that uses the rig shares one, so solving changes nothing but the solved pose.
 **/
class Solver {
 public:
    explicit Solver(const animation::constraint::Constraint& constraint);
    virtual ~Solver() = default;

    const animation::constraint::Constraint& constraint() const noexcept;

    /**
     * Pose the joints the constraint writes, mixing by its weight over what they hold.
     *
     * rig::solve() calls this only for a constraint that is on, has a weight above 0, is not left
     * out by the skin, and names joints the rig has.
     *
     * @param values as many numbers and switches as the constraint has
     * @param subject the rig, what its slots show and the skin
     * @param pose what the clips and the constraints listed before this one left
     **/
    virtual void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const = 0;

 private:
    animation::constraint::Constraint constraint_;
};

};  // namespace v3d::animation::rig::constraint
