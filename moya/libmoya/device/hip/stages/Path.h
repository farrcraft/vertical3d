/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/integrate/PathState.h>

#include <cstdint>

namespace v3d::moya::device::hip::stages {

struct Wave;

/**
 * One path's state as the HIP device's stages reach it: a reference to its own element of each of
 * a wave's arrays, its index in them, and the wave. MOYA_PATH reads a field through it as it reads
 * one of the CPU's PathState, so stage code reads either. A light sample's shadow ray is appended
 * to the wave's shadow rays, as the HIP device's cast() says.
 **/
struct Path {
#define MOYA_HIP_PATH_REFERENCE(type, name) type & name;
    MOYA_PATH_FIELDS(MOYA_HIP_PATH_REFERENCE)
#undef MOYA_HIP_PATH_REFERENCE
    std::uint32_t index;
    const Wave * wave;
};

};  // namespace v3d::moya::device::hip::stages
