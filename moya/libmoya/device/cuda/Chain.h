/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/figure/Part.h>
#include <moya/libmoya/kernel/geometry/Hit.h>

#include <cstdint>

namespace v3d::moya::device::cuda {

/** The chain of instances on a hit's path through OptiX's structures, and what it places. **/
struct Chain {
    std::uint32_t instances[kernel::geometry::kInstanceDepth] {};
    std::uint32_t depth { 0 };
    bool cutOut { false };
    std::uint32_t geometry { 0 };
    kernel::geometry::figure::Part part;
};

};  // namespace v3d::moya::device::cuda
