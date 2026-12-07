/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include "Shape.h"

namespace v3d::moya::hydra::prim {

/**
 * A basis curves prim, as the scene index's basis curves, primvars, xform, visibility, purpose and
 * instancing schemas give it: one part, of moya's `curves`.
 *
 * **Its type, basis and wrap are moya's**: `bspline` is `b-spline` and `catmullRom` is
 * `catmull-rom`. A basis moya does not name is noted, and evaluated as `bezier`.
 *
 * **A pinned curve is a nonperiodic one with a phantom point at each end**, as USD defines it:
 * `2 * P[0] - P[1]` before the first point, and `2 * P[n-1] - P[n-2]` after the last. Its vertex
 * primvars and widths are extended alike, a float by the same rule and any other by repeating
 * its end. Only a cubic `bspline` or `catmullRom` curve gains them, since pinning changes no
 * other.
 *
 * **Curves with indices have their points and vertex primvars picked by them.**
 *
 * **Its widths are diameters**: a constant width is its `constantWidth`, and a width for each
 * vertex or varying value its `width`. A width for each curve is given to each of its vertices.
 *
 * **Curves without normals are tubes, and with normals are ribbons**, as USD images them: a
 * `round` profile, or a `flat` one. moya's flat curves face the ray, so a ribbon's normals shade
 * it as its `N`, and do not turn it.
 *
 * **Its primvars are read at a time from the frame.**
 **/
Shape curvesOf(const PXR_NS::HdContainerDataSourceHandle & prim, float time);

};  // namespace v3d::moya::hydra::prim
