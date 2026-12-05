/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * The CUDA device's traversal in a counted render. It traces through the device's own, and adds
 * each ray to one of two counts: rays[0] for those traced for their nearest hit, and rays[1] for
 * those traced for whether they meet anything. Each ray is its own atomic add, since OptiX's
 * programs make no warp votes.
 *
 * Only the CUDA device's programs define nearest() and any().
 **/
struct Counted {
    DeviceTraversal traversal;
    std::uint32_t * rays { nullptr };

    template <typename G>
    MOYA_KERNEL kernel::geometry::Hit nearest(const kernel::geometry::Ray & ray, G & filter) const;

    template <typename G>
    MOYA_KERNEL bool any(const kernel::geometry::Ray & ray, G & filter) const;
};

};  // namespace v3d::moya::device::cuda
