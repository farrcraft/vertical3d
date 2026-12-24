/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// The HIP device's traversal through HIP RT, and the custom functions HIP RT calls. Compiled by
// ROCm's clang as HIP alone, into the one source of kernels that links HIP RT's device code.

#include <hiprt/hiprt_device.h>

#include <moya/libmoya/device/hip/Asking.h>
#include <moya/libmoya/device/hip/Chain.h>
#include <moya/libmoya/device/hip/Counted.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/kernel/geometry/figure/Front.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>
#include <moya/libmoya/kernel/geometry/primitive/ShapeHit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/primitive/Shear.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>
#include <limits>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::device::hip {

/** Asks a filter of a type, which may be const, whether it counts a hit. **/
template <typename F>
__device__ bool countsBy(void * filter, const kernel::geometry::Hit & hit) {
    return static_cast<F *>(filter)->counts(hit);
}

/** A filter's address, as Asking holds it, which countsBy() gives back its type. **/
template <typename F>
__device__ void * erased(F & filter) {
    return const_cast<void *>(static_cast<const void *>(&filter));  // NOLINT(cppcoreguidelines-pro-type-const-cast)
}

/**
 * The chain of a hit of HIP RT's, read level by level from the slots of the scene each level
 * entered, starting at the scene a ray starts from.
 **/
__device__ inline Chain chainOf(const Traversal & traversal, const hiprtHit & hit) {
    Chain out;
    std::uint32_t scene = traversal.root;
    for (std::uint32_t level = 0; level < kernel::geometry::kInstanceDepth && scene != kNoScene; ++level) {
        const std::uint32_t id = hit.instanceIDs[level];
        if (id == hiprtInvalidValue) {
            break;
        }
        const Slot & slot = traversal.slots[traversal.scenes[scene] + id];
        out.instances[level] = slot.id;
        out.depth = level + 1U;
        out.part.enter(slot.figure, slot.order, level);
        out.cutOut = slot.cut == Cut::Inherited ? out.cutOut : slot.cut == Cut::Out;
        out.geometry = slot.geometry;
        scene = slot.scene;
    }
    return out;
}

/** moya's hit of a primitive on a chain. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then the time
__device__ inline kernel::geometry::Hit hitOf(const Chain & chain, std::uint32_t primitive, float distance, glm::vec2 uv, float time) {
    kernel::geometry::Hit out;
    out.distance = distance;
    out.primitive = primitive;
    out.uv = uv;
    out.time = time;
    for (std::uint32_t level = 0; level < chain.depth; ++level) {
        out.instances[level] = chain.instances[level];
    }
    out.depth = chain.depth;
    return out;
}

/**
 * Whether a hit is one a search for the nearest keeps in its front, which this then offers it. HIP
 * RT is told to refuse such a hit, whatever the front makes of it.
 **/
__device__ inline bool offered(const Asking & asking, const Chain & chain, const kernel::geometry::Hit & hit) {
    if (asking.front == nullptr || !chain.part.placed()) {
        return false;
    }
    asking.front->offer(chain.part, hit, [&](const kernel::geometry::Hit & part) {
        return asking.counts(asking.filter, part);
    });
    return true;
}

/**
 * Whether a ray, in the space of the geometry a hit's chain places, meets the primitive of the
 * hit's box at a place the filter counts, and the nearest such place. A box of a geometry that
 * moves holds one segment of time, and a ray outside it meets nothing there.
 **/
__device__ inline bool intersect(const Asking & asking, const hiprtRay & ray, hiprtHit & hit) {
    const Traversal & traversal = *asking.traversal;
    const Chain chain = chainOf(traversal, hit);
    const kernel::geometry::Primitives::Held & held = traversal.primitives.geometries[chain.geometry];
    const std::uint32_t segments = segmentsOf(held);
    const std::uint32_t primitive = hit.primID / segments;
    if (segments > 1U) {
        const kernel::geometry::Sampled times = timesOf(held);
        const kernel::geometry::Between at = kernel::geometry::between(
            [&](std::uint32_t sample) {
                return traversal.primitives.times[times.times + sample];
            },
            times.samples, asking.held);
        const std::uint32_t segment = at.at < segments ? at.at : segments - 1U;
        if (segment != hit.primID % segments) {
            return false;
        }
    }
    kernel::geometry::Ray own;
    own.origin = glm::vec3 { ray.origin.x, ray.origin.y, ray.origin.z };
    own.direction = glm::vec3 { ray.direction.x, ray.direction.y, ray.direction.z };
    own.start = ray.minT;
    own.end = ray.maxT;
    own.time = asking.held;
    const kernel::geometry::primitive::Shear shear = kernel::geometry::primitive::Shear::of(own);
    const auto meets = [&](float from, float to, kernel::geometry::primitive::ShapeHit & out) {
        return traversal.primitives.meets(shear, chain.geometry, primitive, own, from, to, out);
    };
    const auto accepts = [&](const kernel::geometry::primitive::ShapeHit & found) {
        if (!chain.cutOut && !chain.part.placed()) {
            return true;
        }
        const kernel::geometry::Hit met = hitOf(chain, primitive, found.distance, found.uv, asking.time);
        return !offered(asking, chain, met) && (!chain.cutOut || asking.counts(asking.filter, met));
    };
    kernel::geometry::primitive::ShapeHit found;
    if (!kernel::geometry::primitive::nearestAccepted(held.form, own.start, own.end, meets, accepts, found)) {
        return false;
    }
    hit.t = found.distance;
    hit.uv = hiprtFloat2 { found.uv.x, found.uv.y };
    hit.primID = primitive;
    return true;
}

/**
 * Whether a hit on a triangle is refused: one on a figure's part by a search for the nearest, and
 * one on a cut-out surface where the filter refuses it.
 **/
__device__ inline bool refuses(const Asking & asking, const hiprtHit & hit) {
    const Chain chain = chainOf(*asking.traversal, hit);
    if (!chain.cutOut && !chain.part.placed()) {
        return false;
    }
    const kernel::geometry::Hit met = hitOf(chain, hit.primID, hit.t, glm::vec2 { hit.uv.x, hit.uv.y }, asking.time);
    return offered(asking, chain, met) || (chain.cutOut && !asking.counts(asking.filter, met));
}

/**
 * A ray as HIP RT traces it. Its end is held to the largest number, since the GPU's triangle test
 * gives a miss a distance of infinity, which HIP RT counts as a hit on a ray that ends there.
 **/
__device__ inline hiprtRay rayOf(const kernel::geometry::Ray & ray) {
    hiprtRay out;
    out.origin = hiprtFloat3 { ray.origin.x, ray.origin.y, ray.origin.z };
    out.direction = hiprtFloat3 { ray.direction.x, ray.direction.y, ray.direction.z };
    out.minT = ray.start;
    out.maxT = fminf(ray.end, std::numeric_limits<float>::max());
    return out;
}

/** The ray's time held to the shutter. **/
__device__ inline float heldOf(const Traversal & traversal, float time) {
    return fmaxf(traversal.open, fminf(time, traversal.close));
}

template <typename F>
MOYA_KERNEL kernel::geometry::Hit Traversal::nearest(const kernel::geometry::Ray & ray, F & filter) const {
    kernel::geometry::Hit out;
    out.time = ray.time;
    if (scene == nullptr) {
        return out;
    }
    kernel::geometry::figure::Front front;
    Asking asking {
        .traversal = this, .time = ray.time, .held = heldOf(*this, ray.time), .filter = erased(filter), .counts = &countsBy<F>, .front = &front
    };
    kernel::geometry::Ray looked = ray;
    hiprtHit hit;
    do {
        hiprtSceneTraversalClosest traced(static_cast<hiprtScene>(scene), rayOf(looked), ray.kind, hiprtTraversalHintDefault, &asking,
            static_cast<hiprtFuncTable>(functions), 0, asking.held);
        // a second look ends at the hit of the first, so it finds none but a figure's
        const hiprtHit met = traced.getNextHit();
        if (met.hasHit()) {
            hit = met;
            looked.end = met.t;
        }
    } while (front.again(looked.end));
    if (front.found()) {
        return front.hit();
    }
    if (!hit.hasHit()) {
        return out;
    }
    return hitOf(chainOf(*this, hit), hit.primID, hit.t, glm::vec2 { hit.uv.x, hit.uv.y }, ray.time);
}

template <typename F>
MOYA_KERNEL bool Traversal::any(const kernel::geometry::Ray & ray, F & filter) const {
    if (scene == nullptr) {
        return false;
    }
    Asking asking { .traversal = this, .time = ray.time, .held = heldOf(*this, ray.time), .filter = erased(filter), .counts = &countsBy<F> };
    hiprtSceneTraversalAnyHit traced(static_cast<hiprtScene>(scene), rayOf(ray), ray.kind, hiprtTraversalHintDefault, &asking,
        static_cast<hiprtFuncTable>(functions), 0, asking.held);
    return traced.getNextHit().hasHit();
}

/** Adds one to a count for each thread of the wavefront that runs this now, in one atomic add. **/
__device__ inline void tallied(std::uint32_t * count) {
    const auto active = __activemask();
    if (__lane_id() == static_cast<unsigned int>(__ffsll(active) - 1)) {
        atomicAdd(count, static_cast<std::uint32_t>(__popcll(active)));
    }
}

template <typename F>
MOYA_KERNEL kernel::geometry::Hit Counted::nearest(const kernel::geometry::Ray & ray, F & filter) const {
    tallied(&rays[0]);
    return traversal.nearest(ray, filter);
}

template <typename F>
MOYA_KERNEL bool Counted::any(const kernel::geometry::Ray & ray, F & filter) const {
    tallied(&rays[1]);
    return traversal.any(ray, filter);
}

};  // namespace v3d::moya::device::hip

/** HIP RT's custom intersection: moya's own test of a box's primitive, for every custom one. **/
HIPRT_DEVICE bool intersectFunc(std::uint32_t /*type*/, std::uint32_t /*rayType*/, const hiprtFuncTableHeader & /*table*/, const hiprtRay & ray, void * payload,
    hiprtHit & hit) {
    return v3d::moya::device::hip::intersect(*static_cast<const v3d::moya::device::hip::Asking *>(payload), ray, hit);
}

/**
 * HIP RT's filter, which refuses a hit by returning true. A custom geometry's hits were asked
 * about by its intersection, so only a filtered mesh's are asked about here.
 **/
HIPRT_DEVICE bool filterFunc(std::uint32_t type, std::uint32_t /*rayType*/, const hiprtFuncTableHeader & /*table*/, const hiprtRay & /*ray*/, void * payload,
    const hiprtHit & hit) {
    if (type != v3d::moya::device::hip::kFiltered) {
        return false;
    }
    return v3d::moya::device::hip::refuses(*static_cast<const v3d::moya::device::hip::Asking *>(payload), hit);
}
