/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

/** How a ray that passes the parts of a figure goes on through it. **/
namespace v3d::moya::kernel::integrate::figure {

/**
 * The filter of a search that passes surfaces one at a time. It counts every hit but those of the
 * figure the ray is within that are not below the part it passed last. passed is the hit on that
 * part, or null where the ray is within no figure.
 **/
struct Beneath {
    const surface::Surfaces & surfaces;
    const geometry::Hit * passed { nullptr };

    MOYA_KERNEL bool counts(const geometry::Hit & hit) const {
        return passed == nullptr || !surfaces.together(*passed, hit) || surfaces.over(*passed, hit);
    }
};

};  // namespace v3d::moya::kernel::integrate::figure
