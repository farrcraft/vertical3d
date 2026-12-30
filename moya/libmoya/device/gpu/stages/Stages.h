/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// The stages of a pass on a GPU, each the work of one item of a launch, and the list every back end
// makes its entries from. Compiled by a GPU's compiler alone.

#include <moya/libmoya/device/gpu/stages/Params.h>
#include <moya/libmoya/device/gpu/stages/Staging.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/device/gpu/stages/Wave.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/Paths.h>

#include <cstdint>

/**
 * Every stage of a pass, as X(entry, stage): the name a back end gives the stage's entry, and the
 * function of v3d::moya::device::gpu::stages that runs one item of it. A back end makes two
 * entries of each, over its own traversal: the entry, and its counted twin, whose name ends in
 * _counted and which traces through a traversal that counts its rays. A launch of either runs one
 * item for each of the parameters' count.
 **/
#define MOYA_GPU_STAGES(X)                     \
    X(moya_uncover, uncover)                   \
    X(moya_generate, generate)                 \
    X(moya_generate_again, generateAgain)      \
    X(moya_intersect, intersect)               \
    X(moya_shade_medium, shadeMedium)          \
    X(moya_sort_sum, sortSum)                  \
    X(moya_sort, sortPaths)                    \
    X(moya_shade_surface, shadeSurface)        \
    X(moya_shade_blended, shadeBlended)        \
    X(moya_leave_scene, leaveScene)            \
    X(moya_shadow, shadow)                     \
    X(moya_accumulate, accumulate)

namespace v3d::moya::device::gpu::stages {

/** Empties a record of what a camera sample covers, before a pass's waves. **/
template <kernel::geometry::Traversal T>
__device__ void uncover(const Params<T> & stages, std::uint32_t at) {
    uncovered(stages, at);
}

/** The generate stage of a path of a wave. **/
template <kernel::geometry::Traversal T>
__device__ void generate(const Params<T> & stages, std::uint32_t at) {
    generated(stages, at);
}

/** The generate stage of a path of a wave's list to generate again. **/
template <kernel::geometry::Traversal T>
__device__ void generateAgain(const Params<T> & stages, std::uint32_t at) {
    generated(stages, stages.wave.again[at]);
}

/** The intersect stage of a path of a wave's list to intersect. **/
template <kernel::geometry::Traversal T>
__device__ void intersect(const Params<T> & stages, std::uint32_t at) {
    staged(stages, stages.wave.intersecting, at, [](const auto & paths, auto & state) { return kernel::integrate::intersect(paths, state); });
}

/** The medium stage of a path of a wave's list. **/
template <kernel::geometry::Traversal T>
__device__ void shadeMedium(const Params<T> & stages, std::uint32_t at) {
    staged(stages, kMediumList, at, [](const auto & paths, auto & state) { return kernel::integrate::shadeMedium(paths, state); });
}

/** Where each of a wave's buckets starts in the sorted list. A launch of it runs one item. **/
template <kernel::geometry::Traversal T>
__device__ void sortSum(const Params<T> & stages, std::uint32_t /*at*/) {
    summed(stages);
}

/** A path of a wave's surface list, placed in the sorted list by its bucket. **/
template <kernel::geometry::Traversal T>
__device__ void sortPaths(const Params<T> & stages, std::uint32_t at) {
    sorted(stages, at);
}

/**
 * The surface stage of a path of a wave's list: the surface list, or the sorted one. It is for a
 * scene that holds no blended surface.
 **/
template <kernel::geometry::Traversal T>
__device__ void shadeSurface(const Params<T> & stages, std::uint32_t at) {
    staged(stages, stages.wave.shading, at, [](const auto & paths, auto & state) { return kernel::integrate::shadeSurface<false>(paths, state); });
}

/** The surface stage of a scene that holds a blended surface, which runs in place of the other. **/
template <kernel::geometry::Traversal T>
__device__ void shadeBlended(const Params<T> & stages, std::uint32_t at) {
    staged(stages, stages.wave.shading, at, [](const auto & paths, auto & state) { return kernel::integrate::shadeSurface<true>(paths, state); });
}

/** The leave stage of a path of a wave's list. **/
template <kernel::geometry::Traversal T>
__device__ void leaveScene(const Params<T> & stages, std::uint32_t at) {
    staged(stages, kLeaveList, at, [](const auto & paths, auto & state) { return kernel::integrate::leaveScene(paths, state); });
}

/** The shadow stage of one of a wave's shadow rays. **/
template <kernel::geometry::Traversal T>
__device__ void shadow(const Params<T> & stages, std::uint32_t at) {
    shadowed(stages, at);
}

/** The accumulate stage of a pixel of a wave. **/
template <kernel::geometry::Traversal T>
__device__ void accumulate(const Params<T> & stages, std::uint32_t at) {
    accumulated(stages, at);
}

};  // namespace v3d::moya::device::gpu::stages
