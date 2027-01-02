/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Curve.h>

namespace v3d::interchange::internal {

/**
 * Multiply a curve's points and handles by a factor. A NURBS curve's weights and knots are kept.
 **/
void scaleCurve(v3d::curve::Curve* curve, float factor);

};  // namespace v3d::interchange::internal
