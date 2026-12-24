/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Spring.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Values.h>

#include <cstddef>
#include <vector>

namespace v3d::animation::internal {

/**
 * Write the numbers a clip keys into each constraint's values. Keys that are malformed, or name
 * a constraint or a number that is not there, are skipped.
 **/
void sampleNumbers(const constraint::Keys& keys, float time, std::vector<constraint::Values>* values);

/**
 * Write the switches a clip keys, skipping keys as sampleNumbers() does.
 **/
void sampleSwitches(const constraint::Keys& keys, float time, std::vector<constraint::Values>* values);

/**
 * Two constraints' numbers mixed. The rest is from's.
 **/
constraint::Values mixed(const constraint::Values& from, const constraint::Values& to, float weight);

/**
 * How far each number went from a reference. The rest is the values' own.
 **/
constraint::Values difference(const constraint::Values& values, const constraint::Values& reference);

/**
 * Values with a weighted change of their numbers added. The rest is the base's.
 **/
constraint::Values added(const constraint::Values& base, const constraint::Values& change, float weight);

/**
 * The values a constraint solves with: a pose's, or the ones it is set up with when the pose holds
 * none that fit it.
 *
 * @param rule the constraint
 * @param posed the values a pose holds for each constraint
 * @param index the constraint's place in the list
 * @param setup filled and returned when the pose's do not fit
 **/
const constraint::Values& fitting(const constraint::Constraint& rule, const std::vector<constraint::Values>& posed, std::size_t index,
    constraint::Values* setup);

/**
 * Solve one constraint, unless it is off, weighs nothing or names a joint the pose lacks.
 *
 * @tparam Solver a skeleton's or a rig's
 * @tparam Subject what the solver is given of the figure
 * @tparam Solved the solved pose the solver writes
 * @param out the pose so far, and written to
 **/
template <typename Solver, typename Subject, typename Solved>
void solveOne(const Solver& solver, const constraint::Values& values, const Subject& subject, Solved* out) {
    if (values.on() && values.weight() > 0.0F && solver.constraint().within(out->size())) {
        solver.solve(values, subject, out);
    }
}

/**
 * Move one constraint's spring on, or put it at rest when the constraint is off or names a joint
 * the pose lacks.
 *
 * @param pose the pose so far
 * @param spring the one the subject holds, and written to
 **/
template <typename Solver, typename Subject, typename Solved>
void advanceOne(const Solver& solver, const constraint::Values& values, const Subject& subject, const Spring::Step& step, const Solved& pose,
    Spring* spring) {
    if (values.on() && solver.constraint().within(pose.size())) {
        solver.advance(values, subject, step, pose, spring);
    } else {
        *spring = Spring{};
    }
}

};  // namespace v3d::animation::internal
