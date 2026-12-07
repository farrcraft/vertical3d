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
 * A points prim, as the scene index's primvars, xform, visibility, purpose and instancing schemas
 * give it: one part, of moya's `points`, each point a sphere.
 *
 * **Its widths are diameters**: a constant width is its `constantWidth`, and a width for each
 * point its `width`. Its normals are its `N`, which shade each point. Its primvars are read at a
 * time from the frame.
 **/
Shape pointsOf(const PXR_NS::HdContainerDataSourceHandle & prim, float time);

};  // namespace v3d::moya::hydra::prim
