/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>

namespace v3d::interchange::constraint {

/**
 * @return whether two sets of keys hold the same tracks and resets, in the same order
 **/
bool same(const v3d::animation::constraint::Keys& one, const v3d::animation::constraint::Keys& other);

};  // namespace v3d::interchange::constraint
