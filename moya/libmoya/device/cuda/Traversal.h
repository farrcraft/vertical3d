/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/Placing.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/figure/Beneath.h>
#include <moya/libmoya/kernel/integrate/opacity/Keeping.h>
#include <moya/libmoya/kernel/integrate/opacity/Passing.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * The CUDA device's traversal: OptiX's acceleration structures, which its hardware traverses, and
 * moya's own tests for every primitive but a triangle.
 *
 * A group placed at each depth of a chain is its own instance acceleration structure, so a chain
 * is never deeper than kernel::geometry::kInstanceDepth. A mesh is triangles, with keys when it
 * deforms. Points, quadrics and curves are boxes, one for each primitive at each key, which an
 * intersection program tests at the ray's time. A moving instance holds an SRT motion transform.
 *
 * A ray's time is held to the shutter, its kind masks the instances it meets, and a hit's chain is
 * read from the instances on its path, each named by its index in the scene. The filter is asked
 * about a hit only when the chain names a material that is cut out, or places a part of a figure.
 * nearest() never accepts a hit on a part, since OptiX would then pass over the parts behind it. It
 * keeps them in a figure::Front.
 *
 * OptiX's programs make no indirect calls, so the any-hit and intersection programs reach a
 * filter through a list of the filter types a module's programs trace with, which F names. A ray
 * traced with a filter of any other type does not compile.
 *
 * Only the CUDA device's programs define nearest(), any() and the programs' bodies. libmoya fills
 * the traversal and passes it to a program, and never calls them.
 **/
template <typename... F>
struct Traversal {
    /** OptiX's traversable a ray starts from, or 0 when nothing is placed. **/
    std::uint64_t handle { 0 };

    /** Each instance, by its index in the scene. **/
    kernel::Array<Placing> placings;

    kernel::geometry::Primitives primitives;

    /** The times the shutter opens and closes. **/
    float open { 0.0F };
    float close { 0.0F };

    template <typename G>
    MOYA_KERNEL kernel::geometry::Hit nearest(const kernel::geometry::Ray & ray, G & filter) const;

    template <typename G>
    MOYA_KERNEL bool any(const kernel::geometry::Ray & ray, G & filter) const;

    /**
     * The intersection program's body. It asks whether the ray, in the space of the geometry its
     * chain places, meets the box's primitive at a place the filter counts, and reports the
     * nearest such place. The primitive is tested at the ray's time held to the shutter.
     **/
    MOYA_KERNEL static void intersection();

    /**
     * The any-hit program's body, which a mesh some cut-out chain reaches runs once for each
     * triangle a ray crosses. The filter is asked about the hit when its chain is cut out, and a
     * hit it refuses is passed through. A mesh some figure's chain reaches runs it too, and a
     * search for the nearest hit passes through every part.
     **/
    MOYA_KERNEL static void anyHit();
};

/**
 * The traversal of the CUDA device's own programs. It lists the filters the stages trace with.
 * EveryHit is that of the hit view and of traced rays. A camera or an indirect ray keeps a cut-out
 * hit by its opacity, and a shadow ray gathers what it passes through. A search that passes
 * surfaces one at a time keeps to the parts beneath the one it passed.
 **/
using DeviceTraversal = Traversal<kernel::geometry::EveryHit, kernel::integrate::opacity::Keeping<gpu::stages::Textures>,
kernel::integrate::opacity::Passing<gpu::stages::Textures>, kernel::integrate::figure::Beneath>;

};  // namespace v3d::moya::device::cuda
