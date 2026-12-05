/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::device::hip {

/**
 * The HIP device's traversal in a counted render. It traces through the device's own, and adds each
 * ray to one of two counts: rays[0] for those traced for their nearest hit, and rays[1] for those
 * traced for whether they meet anything. The threads of a wavefront that trace a ray at once add
 * them in one atomic add.
 *
 * Only the HIP device's kernels define nearest() and any().
 **/
struct Counted {
    Traversal traversal;
    std::uint32_t * rays { nullptr };

    template <typename F>
    MOYA_KERNEL kernel::geometry::Hit nearest(const kernel::geometry::Ray & ray, F & filter) const;

    template <typename F>
    MOYA_KERNEL bool any(const kernel::geometry::Ray & ray, F & filter) const;
};

};  // namespace v3d::moya::device::hip
