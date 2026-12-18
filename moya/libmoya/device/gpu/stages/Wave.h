/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/gpu/stages/Path.h>
#include <moya/libmoya/device/gpu/stages/PathArrays.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/guide/Vertices.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::device::gpu::stages {

/** The lists of paths to intersect: one a step reads, and one it appends to for the next. **/
inline constexpr std::uint32_t kIntersectLists = 2;

/** The list of paths the medium stage runs. **/
inline constexpr std::uint32_t kMediumList = 2;

/** The list of paths the surface stage runs. **/
inline constexpr std::uint32_t kSurfaceList = 3;

/** The list of paths the leave stage runs. **/
inline constexpr std::uint32_t kLeaveList = 4;

/** The list of paths the surface stage runs when they are sorted: the surface list, by bucket. **/
inline constexpr std::uint32_t kSortedList = 5;

/** The lists a wave holds. **/
inline constexpr std::uint32_t kLists = 6;

/** The count of a wave's shadow rays, after the lengths of its lists. **/
inline constexpr std::uint32_t kShadowCount = kLists;

/** The count of the paths that missed a page of texture since the counts were last cleared. **/
inline constexpr std::uint32_t kMissedCount = kLists + 1U;

/** The counts a wave holds. **/
inline constexpr std::uint32_t kCounts = kLists + 2U;

/** The width of the grid a list is launched over. An item is its row times it, plus its column. **/
inline constexpr std::uint32_t kListRow = 256;

/**
 * A wave of a GPU's paths: a run of the pass's live pixels, from first, times the pass's
 * samples. Path i is the pixel live[first + i / count]'s sample number i % count of the pass, so a
 * pixel's samples are neighbours, in index order. Path i's slot is i.
 *
 * - live lists the film's pixels that take more samples, row by row, each by its index in the
 *   film. A pixel that takes no more has no path in any wave.
 *
 * - states holds each path's state, and shadows the shadow rays the paths' light samples made.
 * - lists holds kLists lists of path indices, each capacity long: the two lists of paths to
 *   intersect, then those of the medium, surface and leave stages. A stage appends each path it
 *   runs to the list of the stage the path runs next.
 * - counts holds kCounts counts: the length of each list, then of shadows, then how many paths
 *   missed. A stage appends by an atomic.
 * - missed holds a flag for each path, set when one of its lookups missed a page of texture. A
 *   path that missed runs no further stage, and adds no light from its shadow rays.
 * - again lists the paths to generate again once their pages are loaded.
 * - intersecting names the list of paths to intersect that the step reads. A path to intersect
 *   is appended to the other one.
 *
 * A wave whose buckets are not empty sorts the paths the surface stage runs by material, so that
 * neighbouring threads shade the same material.
 *
 * - keys holds each path's bucket, set as it joins the surface list: its hit's material, or
 *   materials for a hit of none.
 * - buckets counts the paths in each bucket, by an atomic as each joins the surface list.
 * - offsets holds where each bucket starts in the sorted list. Before the surface stage, they are
 *   summed from the counts, which are then cleared, and each path is placed at its bucket's next
 *   offset.
 * - shading names the list the surface stage reads: the surface list, or the sorted one.
 *
 * - vertices holds the points each path scattered from that the guiding field trains on, by its
 *   index, and kept how many points its path had kept when each of shadows was cast. A shadow
 *   ray's light reaches its path after the stage that cast it. It is added to the light each
 *   point the path kept after the cast had gathered, as it is on the CPU. Both are empty when the
 *   field does not train.
 **/
struct Wave {
    kernel::Array<std::uint32_t> live;
    PathArrays states;
    kernel::Array<kernel::integrate::shadow::State> shadows;
    kernel::Array<std::uint32_t> lists;
    kernel::Array<std::uint32_t> counts;
    kernel::Array<std::uint32_t> missed;
    kernel::Array<std::uint32_t> again;
    kernel::Array<std::uint32_t> keys;
    kernel::Array<std::uint32_t> buckets;
    kernel::Array<std::uint32_t> offsets;
    kernel::Array<kernel::guide::Vertices> vertices;
    kernel::Array<std::uint32_t> kept;
    std::uint32_t materials { 0 };
    std::uint32_t shading { kSurfaceList };
    std::uint32_t capacity { 0 };
    std::uint32_t first { 0 };
    std::uint32_t pixels { 0 };
    std::uint32_t intersecting { 0 };
};

/**
 * The points a path scattered from that the guiding field trains on: its element of the wave's
 * vertices. A wave holds none when its field does not train, and its paths then keep none.
 **/
MOYA_KERNEL inline kernel::guide::Vertices & verticesOf(Path & state) {
    return state.wave->vertices[state.index];
}

};  // namespace v3d::moya::device::gpu::stages
