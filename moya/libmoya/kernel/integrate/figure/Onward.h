/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/figure/Beneath.h>
#include <moya/libmoya/kernel/integrate/figure/Past.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <cstdint>

namespace v3d::moya::kernel::integrate::figure {

/**
 * A search that passes the surfaces along a ray one at a time, for its nearest hit after each. It
 * passes the parts of a figure from the highest number down, and goes on past the figure after the
 * last. The ray is the search's own, and its start follows the search.
 **/
struct Onward {
    geometry::Ray ray;
    geometry::Hit hit {};

    /** The farthest place at which it has passed a part of the figure it is within, or zero. **/
    float farthest { 0.0F };

    /** How many surfaces it has met, where the parts of one figure count as one. **/
    std::uint32_t met { 0 };

    /**
     * Whether the hit is on the figure whose part was passed before it. Such a hit is at the same
     * place as the one before, so nothing lies between the two.
     **/
    MOYA_KERNEL bool within() const {
        return farthest > 0.0F;
    }

    /** Finds the next hit, which is not found where the ray meets nothing more. **/
    template <geometry::Traversal T>
    MOYA_KERNEL const geometry::Hit & next(const T & traversal, const surface::Surfaces & surfaces) {
        const geometry::Hit passed = hit;
        const Beneath filter { .surfaces = surfaces, .passed = within() ? &passed : nullptr };
        hit = traversal.nearest(ray, filter);
        leave(surfaces, passed, hit, ray, farthest);
        met += within() ? 0U : 1U;
        return hit;
    }

    /** Passes the hit. **/
    MOYA_KERNEL void pass(const surface::Surfaces & surfaces) {
        goOn(surfaces, hit, ray, farthest);
    }
};

};  // namespace v3d::moya::kernel::integrate::figure
