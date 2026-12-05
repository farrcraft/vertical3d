/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/internal/BinaryNode.h>
#include <moya/libmoya/accel/internal/BinaryOf.h>

namespace v3d::moya::accel::internal {

/** A binary hierarchy over still primitives, or part of one. **/
using Binary = BinaryOf<BinaryNode>;

};  // namespace v3d::moya::accel::internal
