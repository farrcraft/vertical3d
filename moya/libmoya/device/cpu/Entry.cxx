/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The source of each of the CPU's libraries, compiled once for each instruction set with
// MOYA_CPU_SSE42, MOYA_CPU_AVX2 or MOYA_CPU_AVX512 defined. It defines the traversal and exports
// the table of entry points, which instantiate the kernel functions for this instruction set.

#include <moya/libmoya/device/cpu/Geometry.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/cpu/ProfileParams.h>
#include <moya/libmoya/device/cpu/Profiled.h>
#include <moya/libmoya/device/cpu/ProfiledTextures.h>
#include <moya/libmoya/device/cpu/Tally.h>
#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/cpu/internal/Boxes.h>
#include <moya/libmoya/device/cpu/internal/Search.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/primitive/Curves.h>
#include <moya/libmoya/kernel/geometry/primitive/ShapeHit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/primitive/Shear.h>
#include <moya/libmoya/kernel/geometry/primitive/Triangle.h>
#include <moya/libmoya/kernel/geometry/primitive/TriangleHit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/integrate/Paths.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/view/HitView.h>

#include <bit>
#include <cmath>
#include <cstdint>

#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#ifdef _MSC_VER
#include <intrin.h>
#else
#include <x86intrin.h>
#endif

#ifdef _WIN32
#define MOYA_CPU_EXPORT extern "C" __declspec(dllexport)
#else
#define MOYA_CPU_EXPORT extern "C" __attribute__((visibility("default")))
#endif

#ifdef MOYA_CPU_AVX512
#define MOYA_CPU_ISA ::v3d::moya::device::cpu::Isa::Avx512
#elifdef MOYA_CPU_AVX2
#define MOYA_CPU_ISA ::v3d::moya::device::cpu::Isa::Avx2
#elifdef MOYA_CPU_SSE42
#define MOYA_CPU_ISA ::v3d::moya::device::cpu::Isa::Sse42
#else
#error "a CPU library names its instruction set"
#endif

namespace v3d::moya::device::cpu {

namespace {

/** The most nodes a traversal holds to visit. A hierarchy 64 deep pushes at most seven a level. **/
constexpr std::uint32_t kStack = 512;

/** A reached child: its slot and the distance the ray enters it at. **/
using Entered = std::uint64_t;

/** Packs a reached child so that ordering packs orders by distance, then slot. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then the slot
Entered pack(float entry, std::uint32_t slot) {
    // a distance that is not negative orders as its bits do
    const float clamped = entry > 0.0F ? entry : 0.0F;
    return (static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(clamped)) << 32U) | slot;
}

std::uint32_t slotOf(Entered entered) {
    return static_cast<std::uint32_t>(entered);
}

float entryOf(Entered entered) {
    return std::bit_cast<float>(static_cast<std::uint32_t>(entered >> 32U));
}

/** The children of a node the ray reaches, nearest first, and how many. **/
std::uint32_t reached(const Node & node, const internal::Reach & reach, float start, float end, Entered * out) {
    float entry[kWidth];
    std::uint32_t mask = internal::reach(node, reach, start, end, entry);
    std::uint32_t count = 0;
    while (mask != 0) {
        const auto slot = static_cast<std::uint32_t>(std::countr_zero(mask));
        mask &= mask - 1U;
        if (slot >= kWidth || node.child[slot] == kEmpty) {
            continue;
        }
        // insertion by distance, which is at most eight long
        const Entered packed = pack(entry[slot], slot);
        std::uint32_t at = count++;
        while (at > 0 && out[at - 1] > packed) {
            out[at] = out[at - 1];
            --at;
        }
        out[at] = packed;
    }
    return count;
}

/** Whether a ray enters an instance: one visible to the ray's kind, with room in the chain. **/
bool enters(const Instance & instance, const kernel::geometry::Ray & ray, std::uint32_t depth) {
    return (instance.visibility & ray.kind) != 0U && depth < kernel::geometry::kInstanceDepth;
}

/**
 * A ray moved into an instance's prototype's space, by the instance's transformation at the ray's
 * time. A distance along it reaches the point the same distance along the ray it was moved from,
 * so hits inside and outside an instance are compared by their distances alone.
 **/
kernel::geometry::Ray into(const Traversal & traversal, const Instance & instance, const kernel::geometry::Ray & ray) {
    const glm::mat4 toPrototype = instance.keyCount > 1 ?
        glm::inverse(kernel::geometry::transformAt(&traversal.keys[instance.keys], instance.keyCount, ray.time)) :
        instance.toPrototype;
    kernel::geometry::Ray out = ray;
    out.origin = glm::vec3(toPrototype * glm::vec4(ray.origin, 1.0F));
    out.direction = glm::vec3(toPrototype * glm::vec4(ray.direction, 0.0F));
    return out;
}

/**
 * Whether a ray meets a primitive of a geometry within [start, end), as the geometry stands at the
 * ray's time, and where. A primitive is a triangle, a round or a flat point, a quadric, or a
 * segment of curves.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the geometry, then the primitive
bool meets(const Traversal & traversal, const kernel::geometry::primitive::Shear & shear, std::uint32_t geometry, std::uint32_t primitive,
    const kernel::geometry::Ray & ray, float start, float end, kernel::geometry::primitive::ShapeHit & hit) {
    const Geometry & held = traversal.geometries[geometry];
    const glm::vec3 * points = traversal.points.data;
    const float * times = traversal.times.data;
    switch (held.form) {
        case kernel::geometry::primitive::Form::Triangles: {
            kernel::geometry::primitive::TriangleHit triangle;
            if (!kernel::geometry::primitive::intersectTriangle(shear, kernel::geometry::sampleAt(held.points, points, times, primitive * 3U, ray.time),
                    kernel::geometry::sampleAt(held.points, points, times, (primitive * 3U) + 1U, ray.time),
                    kernel::geometry::sampleAt(held.points, points, times, (primitive * 3U) + 2U, ray.time), start, end, triangle)) {
                return false;
            }
            hit.distance = triangle.distance;
            hit.uv = triangle.uv;
            return true;
        }
        case kernel::geometry::primitive::Form::RoundPoints:
        case kernel::geometry::primitive::Form::FlatPoints: {
            const glm::vec3 centre = kernel::geometry::sampleAt(held.points, points, times, primitive, ray.time);
            const float radius = 0.5F * kernel::geometry::sampleAt(held.widths, traversal.widths.data, times, primitive, ray.time);
            return held.form == kernel::geometry::primitive::Form::RoundPoints ? kernel::geometry::primitive::intersectSphere(centre, radius, ray, start, end, hit) :
                                                                      kernel::geometry::primitive::intersectFacing(centre, radius, ray, start, end, hit);
        }
        case kernel::geometry::primitive::Form::Quadric:
            return kernel::geometry::primitive::intersectQuadric(kernel::geometry::primitive::sampledQuadric(held.quadric, traversal.quadrics.data, times, ray.time), ray,
                start, end, hit);
        case kernel::geometry::primitive::Form::RoundLinearCurves:
        case kernel::geometry::primitive::Form::FlatLinearCurves:
        case kernel::geometry::primitive::Form::RoundCubicCurves:
        case kernel::geometry::primitive::Form::FlatCubicCurves: {
            const std::uint32_t count = kernel::geometry::primitive::controlsOf(held.form);
            glm::vec4 controls[4];
            for (std::uint32_t control = 0; control < count; ++control) {
                controls[control] = kernel::geometry::sampleAt(held.controls, traversal.controls.data, times, (primitive * count) + control, ray.time);
            }
            const bool closes = traversal.ends[held.ends + primitive] != 0U;
            return kernel::geometry::primitive::intersectCurve(held.form, controls, closes, ray, start, end, hit);
        }
    }
    return false;
}

/**
 * Whether a ray meets a primitive of a geometry within [ray.start, end) at a place the search
 * counts, and the nearest such place. A place the search refuses is passed, and the primitive's
 * places beyond it are asked about, as nearestAccepted() says.
 **/
template <typename F>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the geometry, then the primitive
bool meetsCounted(internal::Search<F> & search, const kernel::geometry::primitive::Shear & shear, std::uint32_t geometry, std::uint32_t primitive,
    const kernel::geometry::Ray & ray, float end, kernel::geometry::primitive::ShapeHit & hit, kernel::geometry::Hit & counted) {
    const auto meetsFrom = [&](float from, float to, kernel::geometry::primitive::ShapeHit & out) {
        return meets(search.traversal, shear, geometry, primitive, ray, from, to, out);
    };
    const auto accepts = [&](const kernel::geometry::primitive::ShapeHit & found) {
        counted = search.hitOn(primitive, found.distance, found.uv);
        return search.counts(counted);
    };
    return kernel::geometry::primitive::nearestAccepted(search.traversal.geometries[geometry].form, ray.start, end, meetsFrom, accepts, hit);
}

/** A node as it stands at a time: a still one as it is, and a moving one interpolated. **/
const Node & nodeAt(const Traversal & traversal, std::uint32_t index, bool moving, float time, Node & scratch) {
    if (!moving) {
        return traversal.nodes[index];
    }
    scratch = internal::at(traversal.motionNodes[index], time);
    return scratch;
}

/** Enters an instance: the chain gains it, and its surfaces are cut out as its material says. **/
template <typename F>
bool enter(internal::Search<F> & search, const Instance & instance) {
    const bool around = search.chain.cutOut;
    search.chain.instances[search.chain.depth++] = instance.id;
    search.chain.cutOut = instance.cut == Cut::Inherited ? around : instance.cut == Cut::Out;
    return around;
}

/** Leaves the instance entered last, and gives the chain back whether it was cut out. **/
template <typename F>
void leave(internal::Search<F> & search, bool around) {
    search.chain.instances[--search.chain.depth] = 0;
    search.chain.cutOut = around;
}

template <typename F>
void nearestFrom(internal::Search<F> & search, const Instance & entered, const kernel::geometry::Ray & ray);

/** Tests a geometry leaf's primitives, keeping the nearest counted hit before the closest. **/
template <typename F>
void nearestInGeometry(internal::Search<F> & search, const kernel::geometry::primitive::Shear & shear, const kernel::geometry::Ray & ray,
    std::uint32_t geometry, const Node & node, std::uint32_t slot) {
    const std::uint32_t leaf = node.child[slot] & ~kLeaf;
    for (std::uint32_t index = 0; index < node.count[slot]; ++index) {
        const std::uint32_t primitive = search.traversal.references[leaf + index];
        kernel::geometry::primitive::ShapeHit hit;
        kernel::geometry::Hit candidate;
        if (!meetsCounted(search, shear, geometry, primitive, ray, search.closest, hit, candidate)) {
            continue;
        }
        search.closest = hit.distance;
        search.hit = candidate;
    }
}

/** Enters each instance of a group's leaf that the ray may enter, and searches its prototype. **/
template <typename F>
void nearestInGroup(internal::Search<F> & search, const kernel::geometry::Ray & ray, const Node & node, std::uint32_t slot) {
    const std::uint32_t leaf = node.child[slot] & ~kLeaf;
    for (std::uint32_t index = 0; index < node.count[slot]; ++index) {
        const Instance & instance = search.traversal.instances[search.traversal.references[leaf + index]];
        if (!enters(instance, ray, search.chain.depth)) {
            continue;
        }
        const bool around = enter(search, instance);
        nearestFrom(search, instance, into(search.traversal, instance, ray));
        leave(search, around);
    }
}

/**
 * Searches the hierarchy of the prototype an instance placed, from its root, for the nearest hit
 * the filter counts before the closest so far. A geometry's leaves hold its primitives, and a
 * group's instances. The ray is in the prototype's own space.
 **/
template <typename F>
void nearestFrom(internal::Search<F> & search, const Instance & entered, const kernel::geometry::Ray & ray) {
    const internal::Reach reach = internal::Reach::of(ray);
    const kernel::geometry::primitive::Shear shear = kernel::geometry::primitive::Shear::of(ray);
    const bool moving = entered.moving != 0U;
    std::uint32_t stack[kStack];
    float stackEntry[kStack];
    std::uint32_t depth = 0;
    stack[depth] = entered.root;
    stackEntry[depth++] = ray.start;
    Node scratch;
    while (depth > 0) {
        --depth;
        if (stackEntry[depth] > search.closest) {
            continue;
        }
        const Node & node = nodeAt(search.traversal, stack[depth], moving, ray.time, scratch);
        Entered children[kWidth];
        const std::uint32_t count = reached(node, reach, ray.start, search.closest, children);
        // leaves first, nearest first; then the inner nodes, farthest pushed first
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t slot = slotOf(children[i]);
            if ((node.child[slot] & kLeaf) == 0) {
                continue;
            }
            if (entered.geometry == kGroup) {
                nearestInGroup(search, ray, node, slot);
            } else {
                nearestInGeometry(search, shear, ray, entered.geometry, node, slot);
            }
        }
        for (std::uint32_t i = count; i > 0 && depth < kStack; --i) {
            const std::uint32_t slot = slotOf(children[i - 1]);
            if ((node.child[slot] & kLeaf) == 0) {
                stack[depth] = node.child[slot];
                stackEntry[depth++] = entryOf(children[i - 1]);
            }
        }
    }
}

template <typename F>
bool anyFrom(internal::Search<F> & search, const Instance & entered, const kernel::geometry::Ray & ray);

/**
 * Whether a hit the filter counts lies on a ray within its interval in a leaf. It may be on a
 * primitive of a geometry's leaf, or inside an instance of a group's leaf that the ray may enter.
 **/
template <typename F>
bool anyInLeaf(internal::Search<F> & search, const Instance & entered, const kernel::geometry::primitive::Shear & shear, const kernel::geometry::Ray & ray,
    const Node & node, std::uint32_t slot) {
    const std::uint32_t leaf = node.child[slot] & ~kLeaf;
    for (std::uint32_t index = 0; index < node.count[slot]; ++index) {
        const std::uint32_t reference = search.traversal.references[leaf + index];
        if (entered.geometry != kGroup) {
            kernel::geometry::primitive::ShapeHit hit;
            kernel::geometry::Hit counted;
            if (meetsCounted(search, shear, entered.geometry, reference, ray, ray.end, hit, counted)) {
                return true;
            }
            continue;
        }
        const Instance & instance = search.traversal.instances[reference];
        if (!enters(instance, ray, search.chain.depth)) {
            continue;
        }
        const bool around = enter(search, instance);
        const bool found = anyFrom(search, instance, into(search.traversal, instance, ray));
        leave(search, around);
        if (found) {
            return true;
        }
    }
    return false;
}

/**
 * Whether a hit the filter counts lies on a ray within its interval in the hierarchy of the
 * prototype an instance placed, read as nearestFrom() reads it.
 **/
template <typename F>
bool anyFrom(internal::Search<F> & search, const Instance & entered, const kernel::geometry::Ray & ray) {
    const internal::Reach reach = internal::Reach::of(ray);
    const kernel::geometry::primitive::Shear shear = kernel::geometry::primitive::Shear::of(ray);
    const bool moving = entered.moving != 0U;
    std::uint32_t stack[kStack];
    std::uint32_t depth = 0;
    stack[depth++] = entered.root;
    Node scratch;
    while (depth > 0) {
        --depth;
        const Node & node = nodeAt(search.traversal, stack[depth], moving, ray.time, scratch);
        Entered children[kWidth];
        const std::uint32_t count = reached(node, reach, ray.start, ray.end, children);
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t slot = slotOf(children[i]);
            const std::uint32_t child = node.child[slot];
            if ((child & kLeaf) != 0) {
                if (anyInLeaf(search, entered, shear, ray, node, slot)) {
                    return true;
                }
            } else if (depth < kStack) {
                stack[depth++] = child;
            }
        }
    }
    return false;
}

/**
 * One pixel of a profiled pass: the integrator's pixel over a traversal that counts into the
 * pixel's tally, and the ticks the whole pixel takes.
 **/
void profiledPaths(const ProfileParams & params, kernel::Item item) {
    const PathParams & from = params.paths;
    Tally & tally = params.tallies[(item.y * from.pixels.width) + item.x];
    const kernel::integrate::Paths<Profiled, ProfiledTextures> paths { static_cast<const kernel::integrate::PathInputs &>(from),
        Profiled { .traversal = from.traversal, .tally = &tally },
        ProfiledTextures { .catalog = from.textures.catalog, .textures = from.textures, .tally = &tally } };
    const std::uint64_t start = __rdtsc();
    kernel::integrate::paths(paths, item);
    tally.whole += __rdtsc() - start;
}

};  // namespace

Instance Traversal::worldOf(const Traversal & traversal) {
    Instance out;
    out.root = traversal.world;
    out.moving = traversal.worldMoving;
    out.geometry = kGroup;
    return out;
}

kernel::geometry::Ray Traversal::held(const Traversal & traversal, const kernel::geometry::Ray & ray) {
    kernel::geometry::Ray out = ray;
    out.time = std::fmax(traversal.open, std::fmin(ray.time, traversal.close));
    return out;
}

template <typename F>
kernel::geometry::Hit Traversal::nearest(const kernel::geometry::Ray & ray, F & filter) const {
    internal::Search<F> search { .traversal = *this, .filter = filter, .chain = {}, .time = ray.time, .closest = ray.end, .hit = {} };
    search.hit.time = ray.time;
    nearestFrom(search, worldOf(*this), held(*this, ray));
    return search.hit;
}

template <typename F>
bool Traversal::any(const kernel::geometry::Ray & ray, F & filter) const {
    internal::Search<F> search { .traversal = *this, .filter = filter, .chain = {}, .time = ray.time, .closest = ray.end, .hit = {} };
    return anyFrom(search, worldOf(*this), held(*this, ray));
}

template <typename F>
kernel::geometry::Hit Profiled::nearest(const kernel::geometry::Ray & ray, F & filter) const {
    const std::uint64_t start = __rdtsc();
    const kernel::geometry::Hit out = traversal.nearest(ray, filter);
    tally->traversing += __rdtsc() - start;
    ++tally->nearest;
    return out;
}

template <typename F>
bool Profiled::any(const kernel::geometry::Ray & ray, F & filter) const {
    const std::uint64_t start = __rdtsc();
    const bool out = traversal.any(ray, filter);
    tally->traversing += __rdtsc() - start;
    ++tally->any;
    return out;
}

std::uint64_t ProfiledTextures::started() {
    return __rdtsc();
}

void ProfiledTextures::finished(kernel::texture::Work work, std::uint64_t mark) const {
    const std::uint64_t ticks = __rdtsc() - mark;
    switch (work) {
        case kernel::texture::Work::Program:
            tally->programs += ticks;
            break;
        case kernel::texture::Work::Lookup:
            tally->lookups += ticks;
            break;
        case kernel::texture::Work::Tracking:
            tally->tracking += ticks;
            break;
        case kernel::texture::Work::Grid:
            tally->grids += ticks;
            break;
        case kernel::texture::Work::Hair:
            tally->hair += ticks;
            break;
    }
}

};  // namespace v3d::moya::device::cpu

/** This library's table, which the CPU device reads when it loads it. **/
MOYA_CPU_EXPORT const v3d::moya::device::cpu::Module * moya_cpu_module() {
    static const v3d::moya::device::cpu::Module module { .version = v3d::moya::device::cpu::kModuleVersion,
        .isa = MOYA_CPU_ISA,
        .hits = &v3d::moya::kernel::view::hits<v3d::moya::device::cpu::Traversal>,
        .trace = &v3d::moya::kernel::geometry::traceRays<v3d::moya::device::cpu::Traversal>,
        .paths = &v3d::moya::kernel::integrate::paths<v3d::moya::device::cpu::Traversal, v3d::moya::device::cpu::Textures>,
        .profiled = &v3d::moya::device::cpu::profiledPaths };
    return &module;
}
