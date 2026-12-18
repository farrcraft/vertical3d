/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// A GPU's stages over a wave of paths, and its way with a light sample's shadow ray. Each stage
// reads textures through the device's pool of pages, and a path whose lookup missed a page runs no
// further. Compiled by a GPU's compiler alone.

#include <moya/libmoya/device/gpu/stages/Vendor.h>

#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/gpu/stages/Params.h>
#include <moya/libmoya/device/gpu/stages/Path.h>
#include <moya/libmoya/device/gpu/stages/Shading.h>
#include <moya/libmoya/device/gpu/stages/Wave.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/film/Combine.h>
#include <moya/libmoya/kernel/integrate/Covered.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/LightSamples.h>
#include <moya/libmoya/kernel/integrate/Paths.h>
#include <moya/libmoya/kernel/integrate/PathState.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/integrate/Stage.h>
#include <moya/libmoya/kernel/integrate/Trail.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Colorimetry.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/texture/Pages.h>

#include <cstdint>
#include <limits>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::device::gpu::stages {

/** A path's state in a wave: its element of each of the wave's arrays. **/
MOYA_KERNEL inline Path pathAt(const Wave & wave, std::uint32_t index) {
    return Path {
#define MOYA_GPU_PATH_AT(type, name) .name = wave.states.name[index],
        MOYA_PATH_FIELDS(MOYA_GPU_PATH_AT)
#undef MOYA_GPU_PATH_AT
            .index = index,
        .wave = &wave };
}

/** Appends a path to one of a wave's lists. **/
MOYA_KERNEL inline void push(const Wave & wave, std::uint32_t list, std::uint32_t index) {
    const std::uint32_t at = atomicAdd(&wave.counts[list], 1U);
    wave.lists[(list * wave.capacity) + at] = index;
}

/**
 * Counts a path that joins the surface list into its bucket, when the wave sorts: that of its
 * hit's material.
 **/
template <kernel::geometry::Traversal T>
MOYA_KERNEL void keyed(const Params<T> & stages, std::uint32_t index) {
    const Wave & wave = stages.wave;
    if (wave.buckets.size == 0U) {
        return;
    }
    const std::uint32_t material = stages.paths.surfaces.materialOf(wave.states.hit[index]);
    const std::uint32_t key = material == kernel::surface::kNoMaterial ? wave.materials : material;
    wave.keys[index] = key;
    atomicAdd(&wave.buckets[key], 1U);
}

/**
 * Appends a path to the list of the stage it runs next, and counts one that joins the surface list
 * into its bucket. A path that has ended joins none.
 **/
template <kernel::geometry::Traversal T>
MOYA_KERNEL void next(const Params<T> & stages, std::uint32_t index, kernel::integrate::Stage stage) {
    const Wave & wave = stages.wave;
    switch (stage) {
        case kernel::integrate::Stage::Intersect:
            push(wave, kIntersectLists - 1U - wave.intersecting, index);
            return;
        case kernel::integrate::Stage::Medium:
            push(wave, kMediumList, index);
            return;
        case kernel::integrate::Stage::Surface:
            keyed(stages, index);
            push(wave, kSurfaceList, index);
            return;
        case kernel::integrate::Stage::Leave:
            push(wave, kLeaveList, index);
            return;
        case kernel::integrate::Stage::Ended:
            return;
    }
}

/**
 * What a GPU does with a light sample's shadow ray: appends its state to the wave's shadow rays.
 * The shadow stage traces it once the stage that made it has run over its whole list, before the
 * path runs another stage.
 *
 * A path that records its pixel's trail traces the ray at once instead, as the CPU does. The
 * events of the light it gathers then come before those of the bounce it goes on by.
 **/
template <kernel::geometry::Traversal T, kernel::texture::Texels X>
MOYA_KERNEL void cast(const kernel::integrate::Paths<T, X> & paths, Path & state, const kernel::integrate::shadow::State & shadow, bool /*timed*/) {
    if (paths.trail.size != 0U && MOYA_PATH(state, sample) == 0U) {
        const kernel::integrate::Passed passed = kernel::integrate::passingOf(paths, shadow);
        MOYA_PATH(state, radiance) += MOYA_PATH(shadow, throughput) * kernel::integrate::lit(paths, shadow, passed);
        return;
    }
    const Wave & wave = *state.wave;
    const std::uint32_t at = atomicAdd(&wave.counts[kShadowCount], 1U);
    wave.shadows[at] = shadow;
    if (wave.kept.size != 0U) {
        wave.kept[at] = verticesOf(state).count;
    }
}

/**
 * The inputs one thread's stage reads, its texture lookups pointed at its own missed flag. The
 * inputs a launch reads are shared by all its threads, so each thread reads a copy.
 **/
template <kernel::geometry::Traversal T>
MOYA_KERNEL kernel::integrate::Paths<T, Textures> flagged(const Params<T> & stages, std::uint32_t & missed) {
    kernel::integrate::Paths<T, Textures> out = stages.paths;
    out.textures.missed = &missed;
    return out;
}

/** Marks a wave's path as having missed a page of texture, and counts it the first time. **/
MOYA_KERNEL inline void miss(const Wave & wave, std::uint32_t index) {
    if (atomicExch(&wave.missed[index], 1U) == 0U) {
        atomicAdd(&wave.counts[kMissedCount], 1U);
    }
}

/** The index a thread of a list's launch runs, or false past the launch's count. **/
__device__ inline bool listed(const Region & region, std::uint32_t count, std::uint32_t & out) {
    kernel::Item at;
    if (!item(region, at)) {
        return false;
    }
    out = (at.y * kListRow) + at.x;
    return out < count;
}

/** The pixel of the film a wave's pixel is. **/
template <kernel::geometry::Traversal T>
MOYA_KERNEL kernel::Item pixelOf(const Params<T> & stages, std::uint32_t pixel) {
    const std::uint32_t at = stages.wave.live[stages.wave.first + pixel];
    return kernel::Item { .x = at % stages.paths.pixels.width, .y = at / stages.paths.pixels.width };
}

/** A path's slot, in the pixels that hold what each of a wave's paths records. **/
MOYA_KERNEL inline kernel::Item slotOf(std::uint32_t index) {
    return kernel::Item { .x = index, .y = 0U };
}

/**
 * Starts a path's records before it is generated: its slot's channels blank and, for its pixel's
 * sample zero, its pixel's trail empty. A path generated again after it missed a page starts its
 * records again.
 **/
template <kernel::geometry::Traversal T>
MOYA_KERNEL void started(const kernel::integrate::Paths<T, Textures> & paths, std::uint32_t slot, kernel::Item pixel, std::uint32_t sample) {
    if (paths.slots.values.size != 0U) {
        float * const kept = paths.slots.at(slotOf(slot));
        kernel::integrate::eachKept(paths, [&](std::uint32_t offset, kernel::film::Combine combine, std::uint32_t components) {
            kernel::film::blank(combine, components, kept + offset);
        });
    }
    if (paths.trail.size != 0U && sample == 0U) {
        const std::uint32_t first = ((pixel.y * paths.pixels.width) + pixel.x) * kernel::integrate::kTrailSteps;
        for (std::uint32_t i = first; i < first + kernel::integrate::kTrailSteps; ++i) {
            paths.trail[i] = kernel::integrate::Step {};
        }
    }
}

/**
 * Starts a generated path's record of what its camera sample covers as that of a sample that met
 * nothing, of its weight, as the CPU's paths() starts it.
 **/
template <kernel::geometry::Traversal T, typename S>
MOYA_KERNEL void uncovering(const kernel::integrate::Paths<T, Textures> & paths, const S & state) {
    if (paths.covered.size != 0U) {
        const glm::uvec2 & pixel = MOYA_PATH(state, pixel);
        paths.covered[kernel::integrate::coveredFrom(paths, pixel.x, pixel.y) + (MOYA_PATH(state, sample) - paths.first)] =
            kernel::integrate::Covered { .weight = MOYA_PATH(state, weight), .depth = std::numeric_limits<float>::infinity() };
    }
}

/**
 * The generate stage of a wave's path. Every field of its state starts as the CPU's does, its slot
 * is its index, it keeps no points for the guiding field, and its missed flag is cleared. Then its
 * records start, its camera sample is drawn, and the path joins the list to intersect. A path
 * generated again after it missed draws the same samples, so it gives what it would have given had
 * it not missed.
 **/
template <kernel::geometry::Traversal T>
__device__ void generated(const Params<T> & stages, std::uint32_t index) {
    const Wave & wave = stages.wave;
    Path state = pathAt(wave, index);
#define MOYA_GPU_PATH_CLEAR(type, name) state.name = type {};
    MOYA_PATH_FIELDS(MOYA_GPU_PATH_CLEAR)
#undef MOYA_GPU_PATH_CLEAR
    MOYA_PATH(state, slot) = index;
    if (wave.vertices.size != 0U) {
        wave.vertices[index].count = 0U;
    }
    wave.missed[index] = 0U;
    const kernel::Item pixel = pixelOf(stages, index / stages.paths.count);
    std::uint32_t missed = 0;
    const kernel::integrate::Paths<T, Textures> paths = flagged(stages, missed);
    const std::uint32_t sample = paths.first + (index % paths.count);
    started(paths, index, pixel, sample);
    kernel::integrate::generate(paths, glm::uvec2 { pixel.x, pixel.y }, sample, state);
    uncovering(paths, state);
    if (missed != 0U) {
        miss(wave, index);
        return;
    }
    push(wave, wave.intersecting, index);
}

/**
 * A stage run on the path at a place in a wave's list. The path joins the list of its next, unless
 * it, or a shadow ray it made, missed a page of texture.
 **/
template <kernel::geometry::Traversal T, typename F>
__device__ void staged(const Params<T> & stages, std::uint32_t list, std::uint32_t at, const F & stage) {
    const Wave & wave = stages.wave;
    const std::uint32_t index = wave.lists[(list * wave.capacity) + at];
    if (wave.missed[index] != 0U) {
        return;
    }
    Path state = pathAt(wave, index);
    std::uint32_t missed = 0;
    const kernel::integrate::Stage after = stage(flagged(stages, missed), state);
    if (missed != 0U) {
        miss(wave, index);
        return;
    }
    next(stages, index, after);
}

/**
 * Where each of a wave's buckets starts in the sorted list: the sum of the counts of the buckets
 * before it. Each count is then cleared for the next step. One thread sums them all.
 **/
template <kernel::geometry::Traversal T>
__device__ void summed(const Params<T> & stages) {
    const Wave & wave = stages.wave;
    std::uint32_t total = 0;
    for (std::uint32_t bucket = 0; bucket < wave.buckets.size; ++bucket) {
        wave.offsets[bucket] = total;
        total += wave.buckets[bucket];
        wave.buckets[bucket] = 0U;
    }
}

/**
 * Places the path at a place in a wave's surface list in the sorted list, at its bucket's next
 * offset. The order of a bucket's paths depends on the order the threads run in, and never
 * reaches the picture, since each path shades alone.
 **/
template <kernel::geometry::Traversal T>
__device__ void sorted(const Params<T> & stages, std::uint32_t at) {
    const Wave & wave = stages.wave;
    const std::uint32_t index = wave.lists[(kSurfaceList * wave.capacity) + at];
    const std::uint32_t to = atomicAdd(&wave.offsets[wave.keys[index]], 1U);
    wave.lists[(kSortedList * wave.capacity) + to] = index;
}

/**
 * The shadow stage of a wave's shadow ray: the ray is traced, and what lit() gives of what passes
 * is added to its path's light. It is multiplied by the throughput the path had when it made the
 * ray, as the CPU adds it. A ray that missed a page of texture marks its path missed instead.
 *
 * While the field trains, the light is also added to what each point the path kept after it cast
 * the ray had gathered. On the CPU, the light reached the path before those points were kept.
 **/
template <kernel::geometry::Traversal T>
__device__ void shadowed(const Params<T> & stages, std::uint32_t at) {
    const Wave & wave = stages.wave;
    const kernel::integrate::shadow::State & shadow = wave.shadows[at];
    const std::uint32_t index = MOYA_PATH(shadow, slot);
    if (wave.missed[index] != 0U) {
        return;
    }
    std::uint32_t missed = 0;
    const kernel::integrate::Paths<T, Textures> paths = flagged(stages, missed);
    const kernel::integrate::Passed passed = kernel::integrate::passingOf(paths, shadow);
    const kernel::spectrum::SampledSpectrum light = kernel::integrate::lit(paths, shadow, passed);
    if (missed != 0U) {
        miss(wave, index);
        return;
    }
    Path state = pathAt(wave, index);
    const kernel::spectrum::SampledSpectrum added = MOYA_PATH(shadow, throughput) * light;
    MOYA_PATH(state, radiance) += added;
    if (wave.kept.size != 0U) {
        kernel::guide::Vertices & vertices = verticesOf(state);
        for (std::uint32_t i = wave.kept[at]; i < vertices.count; ++i) {
            vertices.at[i].before += added;
        }
    }
}

/**
 * The accumulate stage of a wave's pixel: each of its paths added to the pixel in index order, as
 * the CPU's paths() adds its samples. What each path kept in its slot is merged into the film's
 * channels first, and its record of what its camera sample covers takes the light it gathered.
 * While the field trains, each path trains it from the points it kept, once every shadow ray it
 * cast has added its light.
 **/
template <kernel::geometry::Traversal T>
__device__ void accumulated(const Params<T> & stages, std::uint32_t pixel) {
    const kernel::integrate::Paths<T, Textures> & paths = stages.paths;
    const kernel::Item item = pixelOf(stages, pixel);
    for (std::uint32_t i = 0; i < paths.count; ++i) {
        const std::uint32_t index = (pixel * paths.count) + i;
        Path state = pathAt(stages.wave, index);
        if (paths.guide.trains()) {
            verticesOf(state).train(paths.guide, MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths));
        }
        if (paths.slots.values.size != 0U) {
            const float * const kept = paths.slots.at(slotOf(index));
            kernel::integrate::eachKept(paths, [&](std::uint32_t offset, kernel::film::Combine combine, std::uint32_t components) {
                paths.pixels.merge(item, offset, combine, kept + offset, components);
            });
        }
        if (paths.covered.size != 0U) {
            const glm::vec3 rgb = kernel::spectrum::toAcescg(MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths));
            kernel::integrate::Covered & covered = paths.covered[kernel::integrate::coveredFrom(paths, item.x, item.y) + i];
            covered.red = rgb.x;
            covered.green = rgb.y;
            covered.blue = rgb.z;
            covered.held = 1.0F - MOYA_PATH(state, coverage);
        }
        const std::uint32_t sample = paths.first + i;
        const bool half = (sample % paths.run) < (paths.run / 2U);
        paths.pixels.add(item, MOYA_PATH(state, weight), MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths), half, MOYA_PATH(state, coverage));
    }
}

/**
 * Empties a record of what a camera sample covers, as a pixel that takes no more samples leaves
 * each of its records. A pass empties them all before its waves, which fill those of live pixels.
 **/
template <kernel::geometry::Traversal T>
__device__ void uncovered(const Params<T> & stages, std::uint32_t at) {
    stages.paths.covered[at] = kernel::integrate::Covered {};
}

};  // namespace v3d::moya::device::gpu::stages
