/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

/**
 * The order of the parts of one figure. A figure is a cut-out drawing whose parts lie in one plane,
 * and a ray meets them in the order their numbers give, whatever their distances.
 **/
namespace v3d::moya::kernel::geometry::figure {

/** The figure of an instance that is no part of one. **/
inline constexpr std::int32_t kNoFigure = 0;

/**
 * The part of a figure a chain of instances places: that of the innermost instance that names a
 * figure. level is the instance's place in the chain. Two instances that name one figure are parts
 * of the same one only where the chains around them are the same, so a figure in a group that is
 * placed twice is two figures.
 **/
struct Part {
    std::int32_t figure { kNoFigure };
    std::int32_t order { 0 };
    std::uint32_t level { 0 };

    /** Whether the chain places a part of any figure. **/
    MOYA_KERNEL bool placed() const {
        return figure != kNoFigure;
    }

    /** Takes in the next instance of the chain, whose own figure replaces the one around it. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - as the members are declared
    MOYA_KERNEL void enter(std::int32_t named, std::int32_t number, std::uint32_t at) {
        if (named != kNoFigure) {
            figure = named;
            order = number;
            level = at;
        }
    }
};

/** Whether two hits, each on a part of a figure, lie on parts of the same one. **/
MOYA_KERNEL inline bool together(const Part & one, const Hit & oneHit, const Part & other, const Hit & otherHit) {
    if (one.figure != other.figure || one.level != other.level) {
        return false;
    }
    for (std::uint32_t level = 0; level < one.level && level < kInstanceDepth; ++level) {
        if (oneHit.instances[level] != otherHit.instances[level]) {
            return false;
        }
    }
    return true;
}

/**
 * Whether one hit is drawn over another of the same figure. The part of the higher number is over
 * the other. Of parts with one number, the instance the scene made later is over the other, and
 * within an instance the later primitive is. Of two places on one primitive, the nearer is.
 **/
MOYA_KERNEL inline bool over(const Part & one, const Hit & oneHit, const Part & other, const Hit & otherHit) {
    if (one.order != other.order) {
        return one.order > other.order;
    }
    for (std::uint32_t level = one.level; level < kInstanceDepth; ++level) {
        if (oneHit.instances[level] != otherHit.instances[level]) {
            return oneHit.instances[level] > otherHit.instances[level];
        }
    }
    if (oneHit.primitive != otherHit.primitive) {
        return oneHit.primitive > otherHit.primitive;
    }
    return oneHit.distance < otherHit.distance;
}

};  // namespace v3d::moya::kernel::geometry::figure
