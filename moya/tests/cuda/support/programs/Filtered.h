/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::tracing::cuda {

/**
 * A filter that counts a hit on an even primitive alone, or none at all, and counts how often it
 * is asked.
 **/
struct Refusing {
    std::uint32_t * asked { nullptr };
    std::uint32_t all { 0 };

    MOYA_KERNEL bool counts(const v3d::moya::kernel::geometry::Hit & hit) const {
        ++*asked;
        return all == 0U && hit.primitive % 2U == 0U;
    }
};

/** OptiX's traversal of a scene, traced with the filter above alone. **/
using RefusingTraversal = v3d::moya::device::cuda::Traversal<Refusing>;

/**
 * Rays traced through OptiX with the filter above: each ray's nearest hit, whether anything lies
 * on it, and how often each search asked the filter.
 **/
struct Filtered {
    RefusingTraversal traversal;
    v3d::moya::kernel::Array<v3d::moya::kernel::geometry::Ray> rays;
    v3d::moya::kernel::Array<v3d::moya::kernel::geometry::Hit> nearest;
    v3d::moya::kernel::Array<std::uint32_t> any;
    v3d::moya::kernel::Array<std::uint32_t> nearestAsked;
    v3d::moya::kernel::Array<std::uint32_t> anyAsked;

    /** One when the filter refuses every hit. **/
    std::uint32_t all { 0 };
};

};  // namespace v3d::moya::tracing::cuda
