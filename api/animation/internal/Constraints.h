/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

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
 * Solve one constraint of a list, unless it is off, weighs nothing or names a joint the pose lacks.
 * It solves with the values it is set up with when the pose holds none that fit it.
 *
 * @tparam Solver a skeleton's or a rig's
 * @tparam Solved the solved pose the solver writes
 * @tparam Subject what else the solver is given: a rig's subject, or nothing for a skeleton
 * @param solver the constraint
 * @param posed the values a pose holds for each constraint
 * @param index the constraint's place in the list
 * @param out the pose so far, and written to
 * @param subject passed to the solver after the values
 **/
template <typename Solver, typename Solved, typename... Subject>
void solveOne(const Solver& solver, const std::vector<constraint::Values>& posed, std::size_t index, Solved* out, const Subject&... subject) {
    const constraint::Constraint& rule = solver.constraint();
    const bool fits = index < posed.size() && posed[index].numbers.size() == rule.numbers.size() &&
        posed[index].switches.size() == rule.switches.size();
    const constraint::Values setup = fits ? constraint::Values{} : rule.rest();
    const constraint::Values& values = fits ? posed[index] : setup;
    if (values.on() && values.weight() > 0.0F && rule.within(out->size())) {
        solver.solve(values, subject..., out);
    }
}

};  // namespace v3d::animation::internal
