/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/integrate/manifold/Chained.h>
#include <moya/libmoya/kernel/integrate/manifold/Vertex.h>

#include <cstdint>

namespace v3d::moya::kernel::integrate::manifold {

/** The interfaces a walk crosses, from its origin towards the light. **/
struct Chain {
    Vertex vertices[kMostInterfaces];
    std::uint32_t count { 0 };
};

};  // namespace v3d::moya::kernel::integrate::manifold
