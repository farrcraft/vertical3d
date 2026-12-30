/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/Slot.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Sampled.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::device::hip {

/**
 * The HIP device's traversal: HIP RT's hierarchies, which its hardware traverses, and moya's own
 * tests for every primitive but a still triangle.
 *
 * A group placed at each depth of a chain is its own HIP RT scene, so a chain is never deeper than
 * kernel::geometry::kInstanceDepth. A still mesh is a triangle mesh. Points, quadrics, curves and
 * every geometry that moves are boxes, one for each primitive and each segment of time between
 * the geometry's samples. A box's custom function tests the primitive at the ray's time, and
 * refuses a ray outside its segment.
 *
 * A ray's time is held to the shutter, its kind masks the instances it meets, and a hit's chain is
 * read from the scenes' slots. The filter is asked about a hit only when the chain's material is
 * cut out, or the chain places a part of a figure. nearest() never accepts a hit on a part, since
 * HIP RT would then pass over the parts behind it. It keeps them in a figure::Front.
 *
 * Only the HIP device's kernels define nearest() and any(). libmoya fills the traversal and passes
 * it to a kernel, and never calls either.
 **/
struct Traversal {
    /** HIP RT's scene a ray starts from, or null when nothing is placed. **/
    void * scene { nullptr };

    /** HIP RT's table of custom functions. **/
    void * functions { nullptr };

    /** The first slot of each HIP RT scene, in the order the scenes were built. **/
    kernel::Array<std::uint32_t> scenes;
    kernel::Array<Slot> slots;

    /** The index of the scene a ray starts from. **/
    std::uint32_t root { 0 };

    kernel::geometry::Primitives primitives;

    /** The times the shutter opens and closes. **/
    float open { 0.0F };
    float close { 0.0F };

    template <typename F>
    MOYA_KERNEL kernel::geometry::Hit nearest(const kernel::geometry::Ray & ray, F & filter) const;

    template <typename F>
    MOYA_KERNEL bool any(const kernel::geometry::Ray & ray, F & filter) const;
};

/**
 * The samples a geometry's segments of time lie between: its points', its dimensions' or its
 * control points'.
 **/
MOYA_KERNEL inline kernel::geometry::Sampled timesOf(const kernel::geometry::Primitives::Held & held) {
    switch (held.form) {
        case kernel::geometry::primitive::Form::Quadric:
            return held.quadric;
        case kernel::geometry::primitive::Form::RoundLinearCurves:
        case kernel::geometry::primitive::Form::FlatLinearCurves:
        case kernel::geometry::primitive::Form::RoundCubicCurves:
        case kernel::geometry::primitive::Form::FlatCubicCurves:
            return held.controls;
        case kernel::geometry::primitive::Form::Triangles:
        case kernel::geometry::primitive::Form::RoundPoints:
        case kernel::geometry::primitive::Form::FlatPoints:
            break;
    }
    return held.points;
}

/** How many boxes a geometry's primitive is, one for each segment between its samples. **/
MOYA_KERNEL inline std::uint32_t segmentsOf(const kernel::geometry::Primitives::Held & held) {
    const std::uint32_t samples = timesOf(held).samples;
    return samples > 1U ? samples - 1U : 1U;
}

};  // namespace v3d::moya::device::hip
