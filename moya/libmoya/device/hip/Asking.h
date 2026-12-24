/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/kernel/geometry/figure/Front.h>
#include <moya/libmoya/kernel/geometry/Hit.h>

namespace v3d::moya::device::hip {

/**
 * What HIP RT's custom functions read while a ray is traced: the traversal, the ray's own time and
 * its time held to the shutter, and the filter, which is asked through counts. A search for the
 * nearest hit gives a front, which keeps the hits on figures' parts.
 **/
struct Asking {
    using Counts = bool (*)(void * filter, const kernel::geometry::Hit & hit);

    const Traversal * traversal { nullptr };
    float time { 0.0F };
    float held { 0.0F };
    void * filter { nullptr };
    Counts counts { nullptr };
    kernel::geometry::figure::Front * front { nullptr };
};

};  // namespace v3d::moya::device::hip
