/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

/**
 * A prim's transformation from its own space to the world, as the scene index's xform schema
 * gives it flattened, or the identity when it gives none.
 **/
glm::mat4 transformOf(const PXR_NS::HdContainerDataSourceHandle & prim);

};  // namespace v3d::moya::hydra::prim
