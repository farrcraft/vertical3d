/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Basis.h>
#include <api/curve/Curves.h>

#include <vector>

namespace v3d::editor::render {

/**
 * A curve item's curves as basis curves, in runs that share a basis and a wrap, in their order.
 * A renderer evaluates the curves of one request through one basis and one wrap. Each span of a
 * NURBS curve that is weighted, or above cubic, is approximated by four Bezier segments, which
 * keep a circle within 0.05% of its radius.
 **/
std::vector<std::vector<v3d::curve::BasisCurve>> runs(const v3d::curve::Curves& curves);

};  // namespace v3d::editor::render
