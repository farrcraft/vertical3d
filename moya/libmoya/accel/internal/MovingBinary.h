/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/internal/BinaryOf.h>
#include <moya/libmoya/accel/internal/MovingBinaryNode.h>

namespace v3d::moya::accel::internal {

/** A binary hierarchy over moving primitives, or part of one. **/
using MovingBinary = BinaryOf<MovingBinaryNode>;

};  // namespace v3d::moya::accel::internal
