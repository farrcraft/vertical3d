/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/figure/Part.h>

namespace v3d::moya::device::cpu::internal {

/** What a chain holds of the instances around the one it entered last. **/
struct Around {
    bool cutOut { false };
    kernel::geometry::figure::Part part;
};

};  // namespace v3d::moya::device::cpu::internal
