/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// The CUDA device's traversal through OptiX, and the any-hit and intersection programs of a module
// that traces. Compiled by nvcc alone, into a source of programs that defines those programs once,
// through MOYA_CUDA_TRACING.

#include <optix.h>

#include <moya/libmoya/device/cuda/Asking.h>
#include <moya/libmoya/device/cuda/Chain.h>
#include <moya/libmoya/device/cuda/Counted.h>
#include <moya/libmoya/device/cuda/Placing.h>
#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/figure/Front.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>
#include <moya/libmoya/kernel/geometry/primitive/ShapeHit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/primitive/Shear.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cfloat>
#include <concepts>
#include <cstdint>
#include <type_traits>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#if !defined(__CUDACC__)
#error "the CUDA device's traversal is compiled by nvcc"
#endif

namespace v3d::moya::device::cuda {

/** Whether a filter's type is one of a list. **/
template <typename G, typename... F>
inline constexpr bool kListed = (std::is_same_v<std::remove_const_t<G>, F> || ...);

/** The index of a filter's type among a list, which holds it, as Asking holds it. **/
template <typename G, typename... F>
inline constexpr std::uint32_t kKindOf = [] {
    std::uint32_t out = 0;
    bool found = false;
    static_cast<void>(((found = found || std::is_same_v<std::remove_const_t<G>, F>, out += found ? 0U : 1U), ...));
    return out;
}();

/** Whether a filter of a type can be asked through a reference of that type, const or not. **/
template <typename G>
concept Asked = requires(G & filter, const kernel::geometry::Hit & hit) {
    { filter.counts(hit) } -> std::same_as<bool>;
};

/**
 * Asks the filter of a type, by its index among the list, whether it counts a hit. A filter that
 * was const when traced with has a const counts(), which Traversal::nearest() checks.
 **/
template <typename... F>
__device__ bool countsBy(std::uint32_t kind, void * filter, const kernel::geometry::Hit & hit) {
    bool out = true;
    std::uint32_t index = 0;
    static_cast<void>(((index++ == kind ? (out = static_cast<F *>(filter)->counts(hit), true) : false) || ...));
    return out;
}

/** A filter's address, as Asking holds it, which countsBy() gives back its type. **/
template <typename G>
__device__ void * erased(G & filter) {
    return const_cast<void *>(static_cast<const void *>(&filter));  // NOLINT(cppcoreguidelines-pro-type-const-cast)
}

/** The asking a ray carries in its payload's two values, which hold its address. **/
template <typename... F>
__device__ const Asking<F...> & asked() {
    const std::uint64_t address = (static_cast<std::uint64_t>(optixGetPayload_1()) << 32U) | optixGetPayload_0();
    return *reinterpret_cast<const Asking<F...> *>(address);  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast, performance-no-int-to-ptr)
}

/**
 * The chain of instances on a path through OptiX's structures, outermost first, of which handle(i)
 * gives the i-th of size transforms. Motion transforms are skipped, and each instance is read from
 * the placings by its ID, its index in the scene.
 **/
template <typename H>
__device__ Chain chainOf(const kernel::Array<Placing> & placings, unsigned int size, const H & handle) {
    Chain out;
    for (unsigned int i = 0; i < size && out.depth < kernel::geometry::kInstanceDepth; ++i) {
        const OptixTraversableHandle each = handle(i);
        if (optixGetTransformTypeFromHandle(each) != OPTIX_TRANSFORM_TYPE_INSTANCE) {
            continue;
        }
        const std::uint32_t id = optixGetInstanceIdFromHandle(each);
        const Placing & placing = placings[id];
        out.part.enter(placing.figure, placing.order, out.depth);
        out.instances[out.depth] = id;
        ++out.depth;
        out.cutOut = placing.cut == Cut::Inherited ? out.cutOut : placing.cut == Cut::Out;
        out.geometry = placing.geometry;
    }
    return out;
}

/** The chain of the hit an any-hit or intersection program is run for. **/
__device__ inline Chain chainHere(const kernel::Array<Placing> & placings) {
    return chainOf(placings, optixGetTransformListSize(), [](unsigned int i) {
        return optixGetTransformListHandle(i);
    });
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
 * Whether a hit is one a search for the nearest keeps in its front, which this then offers it.
 * OptiX is told to ignore such a hit, whatever the front makes of it.
 **/
template <typename... F>
__device__ bool offered(const Asking<F...> & asking, const Chain & chain, const kernel::geometry::Hit & hit) {
    if (asking.front == nullptr || !chain.part.placed()) {
        return false;
    }
    asking.front->offer(chain.part, hit, [&](const kernel::geometry::Hit & part) {
        return countsBy<F...>(asking.kind, asking.filter, part);
    });
    return true;
}

template <typename... F>
MOYA_KERNEL void Traversal<F...>::intersection() {
#if defined(__CUDA_ARCH__)
    const Asking<F...> & asking = asked<F...>();
    const Traversal<F...> & traversal = *asking.traversal;
    const Chain chain = chainHere(traversal.placings);
    const std::uint32_t primitive = optixGetPrimitiveIndex();
    const float3 origin = optixGetObjectRayOrigin();
    const float3 direction = optixGetObjectRayDirection();
    kernel::geometry::Ray own;
    own.origin = glm::vec3 { origin.x, origin.y, origin.z };
    own.direction = glm::vec3 { direction.x, direction.y, direction.z };
    own.start = optixGetRayTmin();
    own.end = optixGetRayTmax();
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
        return !offered(asking, chain, met) && (!chain.cutOut || countsBy<F...>(asking.kind, asking.filter, met));
    };
    kernel::geometry::primitive::ShapeHit found;
    const kernel::geometry::primitive::Form form = traversal.primitives.geometries[chain.geometry].form;
    if (kernel::geometry::primitive::nearestAccepted(form, own.start, own.end, meets, accepts, found)) {
        optixReportIntersection(found.distance, 0, __float_as_uint(found.uv.x), __float_as_uint(found.uv.y));
    }
#endif
}

template <typename... F>
MOYA_KERNEL void Traversal<F...>::anyHit() {
#if defined(__CUDA_ARCH__)
    const Asking<F...> & asking = asked<F...>();
    const Chain chain = chainHere(asking.traversal->placings);
    if (!chain.cutOut && !chain.part.placed()) {
        return;
    }
    const float2 uv = optixGetTriangleBarycentrics();
    const kernel::geometry::Hit met = hitOf(chain, optixGetPrimitiveIndex(), optixGetRayTmax(), glm::vec2 { uv.x, uv.y }, asking.time);
    if (offered(asking, chain, met) || (chain.cutOut && !countsBy<F...>(asking.kind, asking.filter, met))) {
        optixIgnoreIntersection();
    }
#endif
}

/**
 * Traces a ray through OptiX's structures with the asking in its payload, and leaves the nearest
 * hit, or the first when the flags end the ray there, in the outgoing hit object.
 **/
template <typename... F>
__device__ void traverse(const Asking<F...> & asking, std::uint64_t handle, const kernel::geometry::Ray & ray, unsigned int flags) {
    const auto address = reinterpret_cast<std::uint64_t>(&asking);  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    unsigned int low = static_cast<unsigned int>(address);
    unsigned int high = static_cast<unsigned int>(address >> 32U);
    // OptiX takes no infinite end, and no hit lies farther than the largest float
    optixTraverse(static_cast<OptixTraversableHandle>(handle), make_float3(ray.origin.x, ray.origin.y, ray.origin.z),
        make_float3(ray.direction.x, ray.direction.y, ray.direction.z), ray.start, fminf(ray.end, FLT_MAX), asking.held, ray.kind & 0xffU, flags, 0, 1, 0, low,
        high);
}

/** The ray's time held to the shutter. **/
template <typename... F>
__device__ float heldOf(const Traversal<F...> & traversal, float time) {
    return fmaxf(traversal.open, fminf(time, traversal.close));
}

template <typename... F>
template <typename G>
MOYA_KERNEL kernel::geometry::Hit Traversal<F...>::nearest(const kernel::geometry::Ray & ray, G & filter) const {
    static_assert(kListed<G, F...>, "a ray traced with a filter its traversal does not list");
    static_assert(Asked<G>, "a filter whose counts() cannot be called as it is traced with");
    kernel::geometry::Hit out;
    out.time = ray.time;
#if defined(__CUDA_ARCH__)
    if (handle == 0U) {
        return out;
    }
    kernel::geometry::figure::Front front;
    const Asking<F...> asking { .traversal = this,
        .time = ray.time,
        .held = heldOf(*this, ray.time),
        .filter = erased(filter),
        .kind = kKindOf<G, F...>,
        .front = &front };
    kernel::geometry::Ray looked = ray;
    do {
        traverse(asking, handle, looked, OPTIX_RAY_FLAG_NONE);
        // a second look ends at the hit of the first, so it finds none but a figure's
        if (!optixHitObjectIsHit()) {
            continue;
        }
        const Chain chain = chainOf(placings, optixHitObjectGetTransformListSize(), [](unsigned int i) {
            return optixHitObjectGetTransformListHandle(i);
        });
        glm::vec2 uv { __uint_as_float(optixHitObjectGetAttribute_0()), __uint_as_float(optixHitObjectGetAttribute_1()) };
        if (optixGetPrimitiveType(optixHitObjectGetHitKind()) == OPTIX_PRIMITIVE_TYPE_TRIANGLE) {
            const float2 barycentrics = optixHitObjectGetTriangleBarycentrics();
            uv = glm::vec2 { barycentrics.x, barycentrics.y };
        }
        out = hitOf(chain, optixHitObjectGetPrimitiveIndex(), optixHitObjectGetRayTmax(), uv, ray.time);
        looked.end = out.distance;
    } while (front.again(looked.end));
    return front.found() ? front.hit() : out;
#else
    return out;
#endif
}

template <typename... F>
template <typename G>
MOYA_KERNEL bool Traversal<F...>::any(const kernel::geometry::Ray & ray, G & filter) const {
    static_assert(kListed<G, F...>, "a ray traced with a filter its traversal does not list");
    static_assert(Asked<G>, "a filter whose counts() cannot be called as it is traced with");
#if defined(__CUDA_ARCH__)
    if (handle == 0U) {
        return false;
    }
    const Asking<F...> asking { .traversal = this, .time = ray.time, .held = heldOf(*this, ray.time), .filter = erased(filter), .kind = kKindOf<G, F...> };
    traverse(asking, handle, ray, OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT);
    return optixHitObjectIsHit();
#else
    static_cast<void>(ray);
    static_cast<void>(filter);
    return false;
#endif
}

template <typename G>
MOYA_KERNEL kernel::geometry::Hit Counted::nearest(const kernel::geometry::Ray & ray, G & filter) const {
#if defined(__CUDA_ARCH__)
    atomicAdd(&rays[0], 1U);
#endif
    return traversal.nearest(ray, filter);
}

template <typename G>
MOYA_KERNEL bool Counted::any(const kernel::geometry::Ray & ray, G & filter) const {
#if defined(__CUDA_ARCH__)
    atomicAdd(&rays[1], 1U);
#endif
    return traversal.any(ray, filter);
}

};  // namespace v3d::moya::device::cuda

/**
 * Defines the any-hit and intersection programs of a source of programs that traces through a
 * traversal, which lists the filters its rays are traced with. A source that traces defines them
 * once, under the names the CUDA device's pipelines give its hit groups.
 **/
#define MOYA_CUDA_TRACING(traversal)                                                                                                     \
    extern "C" __global__ void __intersection__moya() {                                                                                  \
        traversal::intersection();                                                                                                       \
    }                                                                                                                                    \
    extern "C" __global__ void __anyhit__moya() {                                                                                        \
        traversal::anyHit();                                                                                                             \
    }
