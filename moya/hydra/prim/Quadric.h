/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include "Shape.h"

namespace v3d::moya::hydra::prim {

/**
 * A sphere, cone or cylinder prim, as moya's quadrics. Each lies along z, as OpenUSD's implicit
 * surface scene index turns it, so its own axis is not read.
 *
 * **A sphere is one part**, a whole `sphere` of its radius.
 *
 * **A cone and a cylinder are closed, as USD defines them.** Each is a group of its side, of the
 * suffix `.side`, and a `disk` for each end, of the suffixes `.top` and `.bottom`.
 * A cone's side is a `cone` whose base lies at z = 0, as the scene index places it. A cylinder's
 * side is a `cylinder` from `-height / 2` to `height / 2`, or a `hyperboloid` when its top and
 * bottom radii differ. A disk faces away from the side, and an end of no radius has none.
 *
 * **Its constant primvars are given to each part.** A primvar of another interpolation is noted
 * and left out, since a quadric has no vertices to hold one by.
 **/
Shape quadricOf(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim);

};  // namespace v3d::moya::hydra::prim
