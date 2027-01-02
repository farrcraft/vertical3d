/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>

#include <vector>

#include "Constraints.h"

namespace v3d::interchange::constraint {

/**
 * Multiply every length of a scene's constraints, and of the keys of them, by a factor.
 *
 * The lengths are the tip of a chain and of a spring, the offset of a joint that follows another,
 * and a path's curve. They are the ends of a range of a translation, a place along a path that is
 * measured as a length, and a spring's wind, gravity and limit. Those a slider's clip keys are
 * scaled too. The direction of a side or of an axis is kept. The lengths of a kind of constraint a
 * game wrote itself are not known, and are kept.
 *
 * @param constraints the scene's constraints
 * @param keys each set of keys of the constraints, such as a clip's
 * @param factor what each length is multiplied by
 **/
void rescale(Constraints* constraints, const std::vector<v3d::animation::constraint::Keys*>& keys, float factor);

};  // namespace v3d::interchange::constraint
