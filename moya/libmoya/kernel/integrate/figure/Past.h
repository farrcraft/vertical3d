/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/figure/Part.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <cmath>
#include <limits>

namespace v3d::moya::kernel::integrate::figure {

/** How far past a surface a ray that passes it goes on, as a share of the distance to it. **/
inline constexpr float kPast = 1.0e-4F;

/**
 * How far past a triangle a ray that goes straight on goes, as a share of the distance to it. It is
 * a few of the steps a float holds, so the ray does not meet the triangle again, and meets a
 * surface that lies just behind it.
 **/
inline constexpr float kJustPast = 1.0e-6F;

/** Where a ray that passes a surface at a distance starts again: a share of it past it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the distance, then the share of it
MOYA_KERNEL inline float past(float distance, float share = kPast) {
    return std::fmax(distance * (1.0F + share), distance + std::numeric_limits<float>::min());
}

/**
 * Moves a ray on past a hit. farthest is the farthest place at which the ray has passed a part of
 * the figure it is within, or zero when it is within none.
 *
 * A ray that passes a part of a figure goes on from where it was, and Beneath keeps it to the parts
 * below the one it passed. A ray that passes any other surface starts again past it, by a share of
 * the distance to it.
 **/
MOYA_KERNEL inline void goOn(const surface::Surfaces & surfaces, const geometry::Hit & hit, geometry::Ray & ray, float & farthest,
    float share = kPast) {
    if (surfaces.figures != 0U && surfaces.partOf(hit).placed()) {
        farthest = std::fmax(farthest, std::fmax(hit.distance, std::numeric_limits<float>::min()));
        return;
    }
    farthest = 0.0F;
    ray.start = past(hit.distance, share);
}

/**
 * Takes a ray out of the figure it is within when what it met next, which may be nothing, is no
 * part of it. The ray then starts just past the figure.
 **/
MOYA_KERNEL inline void leave(const surface::Surfaces & surfaces, const geometry::Hit & passed, const geometry::Hit & met, geometry::Ray & ray, float & farthest) {
    if (!(farthest > 0.0F) || (met.found() && surfaces.together(passed, met))) {
        return;
    }
    ray.start = std::fmax(ray.start, past(farthest));
    farthest = 0.0F;
}

};  // namespace v3d::moya::kernel::integrate::figure
