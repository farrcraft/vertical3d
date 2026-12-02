/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// The HIP device's stages over a wave of paths, and its way with a light sample's shadow ray.
// Each stage reads textures through the device's pool of pages, and a path whose lookup missed a
// page runs no further. Compiled by ROCm's clang as HIP alone.

#include <hip/hip_runtime.h>

#include <moya/libmoya/device/hip/Entry.h>
#include <moya/libmoya/device/hip/Pages.h>
#include <moya/libmoya/device/hip/Region.h>
#include <moya/libmoya/device/hip/stages/Params.h>
#include <moya/libmoya/device/hip/stages/Path.h>
#include <moya/libmoya/device/hip/stages/Wave.h>
#include <moya/libmoya/device/hip/Textures.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/LightSamples.h>
#include <moya/libmoya/kernel/integrate/Paths.h>
#include <moya/libmoya/kernel/integrate/PathState.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/integrate/Stage.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cstdint>

#include <glm/vec2.hpp>

namespace v3d::moya::device::hip::stages {

/** A path's state in a wave: its element of each of the wave's arrays. **/
MOYA_KERNEL inline Path pathAt(const Wave & wave, std::uint32_t index) {
    return Path {
#define MOYA_HIP_PATH_AT(type, name) .name = wave.states.name[index],
        MOYA_PATH_FIELDS(MOYA_HIP_PATH_AT)
#undef MOYA_HIP_PATH_AT
            .index = index,
        .wave = &wave };
}

/** Appends a path to one of a wave's lists. **/
MOYA_KERNEL inline void push(const Wave & wave, std::uint32_t list, std::uint32_t index) {
    const std::uint32_t at = atomicAdd(&wave.counts[list], 1U);
    wave.lists[(list * wave.capacity) + at] = index;
}

/** Appends a path to the list of the stage it runs next. A path that has ended joins none. **/
MOYA_KERNEL inline void next(const Wave & wave, std::uint32_t index, kernel::integrate::Stage stage) {
    switch (stage) {
        case kernel::integrate::Stage::Intersect:
            push(wave, kIntersectLists - 1U - wave.intersecting, index);
            return;
        case kernel::integrate::Stage::Medium:
            push(wave, kMediumList, index);
            return;
        case kernel::integrate::Stage::Surface:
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
 * What the HIP device does with a light sample's shadow ray: appends its state to the wave's
 * shadow rays, with the index of the path that made it. The shadow stage traces it once the
 * stage that made it has run over its whole list, before the path runs another stage.
 **/
template <kernel::geometry::Traversal T, kernel::texture::Texels X>
MOYA_KERNEL void cast(const kernel::integrate::Paths<T, X> & /*paths*/, Path & state, const kernel::integrate::shadow::State & shadow, bool /*timed*/) {
    const Wave & wave = *state.wave;
    const std::uint32_t at = atomicAdd(&wave.counts[kShadowCount], 1U);
    wave.shadows[at] = shadow;
    wave.shadows[at].path = state.index;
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

/** The pixel of the film a wave's path or pixel is for. **/
template <kernel::geometry::Traversal T>
MOYA_KERNEL kernel::Item pixelOf(const Params<T> & stages, std::uint32_t pixel) {
    const std::uint32_t at = stages.wave.first + pixel;
    return kernel::Item { .x = at % stages.paths.pixels.width, .y = at / stages.paths.pixels.width };
}

/**
 * The generate stage of a wave's path: every field of its state as the CPU's starts and its missed
 * flag cleared, then its camera sample, and the path joins the list to intersect. A path of a pixel
 * that takes no more samples is generated no further, and adds nothing. A path generated again
 * after it missed draws the same samples, so it gives what it would have given had it not missed.
 **/
template <kernel::geometry::Traversal T>
__device__ void generated(const Params<T> & stages, std::uint32_t index) {
    const Wave & wave = stages.wave;
    Path state = pathAt(wave, index);
#define MOYA_HIP_PATH_CLEAR(type, name) state.name = type {};
    MOYA_PATH_FIELDS(MOYA_HIP_PATH_CLEAR)
#undef MOYA_HIP_PATH_CLEAR
    wave.missed[index] = 0U;
    const kernel::Item pixel = pixelOf(stages, index / stages.paths.count);
    if (stages.paths.pixels.done(pixel)) {
        return;
    }
    std::uint32_t missed = 0;
    const kernel::integrate::Paths<T, Textures> paths = flagged(stages, missed);
    kernel::integrate::generate(paths, glm::uvec2 { pixel.x, pixel.y }, paths.first + (index % paths.count), state);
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
    next(wave, index, after);
}

/**
 * The shadow stage of a wave's shadow ray: the ray is traced, and what lit() gives of what passes
 * is added to its path's light. It is multiplied by the throughput the path had when it made the
 * ray, as the CPU adds it. A ray that missed a page of texture marks its path missed instead.
 **/
template <kernel::geometry::Traversal T>
__device__ void shadowed(const Params<T> & stages, std::uint32_t at) {
    const Wave & wave = stages.wave;
    const kernel::integrate::shadow::State & shadow = wave.shadows[at];
    const std::uint32_t index = MOYA_PATH(shadow, path);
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
    MOYA_PATH(state, radiance) += MOYA_PATH(shadow, throughput) * light;
}

/**
 * The accumulate stage of a wave's pixel: each of its paths added to the pixel in index order, as
 * the CPU's paths() adds its samples. A pixel that takes no more samples takes none.
 **/
template <kernel::geometry::Traversal T>
__device__ void accumulated(const Params<T> & stages, std::uint32_t pixel) {
    const kernel::integrate::Paths<T, Textures> & paths = stages.paths;
    const kernel::Item item = pixelOf(stages, pixel);
    if (paths.pixels.done(item)) {
        return;
    }
    for (std::uint32_t i = 0; i < paths.count; ++i) {
        const Path state = pathAt(stages.wave, (pixel * paths.count) + i);
        const std::uint32_t sample = paths.first + i;
        const bool half = (sample % paths.run) < (paths.run / 2U);
        paths.pixels.add(item, MOYA_PATH(state, weight), MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths), half, MOYA_PATH(state, coverage));
    }
}

};  // namespace v3d::moya::device::hip::stages
