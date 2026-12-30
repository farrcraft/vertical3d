/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/kernel/geometry/figure/Front.h>
#include <moya/libmoya/kernel/geometry/figure/Part.h>
#include <moya/libmoya/kernel/geometry/Hit.h>

#include <cstdint>
#include <type_traits>
#include <variant>

namespace v3d::moya::device::cpu::internal {

/**
 * What a search keeps as it enters instances and leaves them: the chain of instances the ray is
 * inside, and the filter it asks about hits on surfaces that are cut out. A search for the nearest
 * hit also keeps the nearest the filter counted so far. A figured search follows which part of a
 * figure the chain places, and keeps the front of the figures it met apart from that nearest hit.
 * Any other search does none of that work.
 **/
template <typename F, bool Figured>
struct Search {
    /** The instances a ray is inside, outermost first, and whether their surfaces are cut out. **/
    struct Chain {
        std::uint32_t instances[kernel::geometry::kInstanceDepth] {};
        std::uint32_t depth { 0 };
        bool cutOut { false };

        /** The part of a figure the chain places, which only a figured search follows. **/
        kernel::geometry::figure::Part part;
    };

    const Traversal & traversal;
    F & filter;
    Chain chain;

    /** The time of the ray the search began with, which every hit it offers holds. **/
    float time { 0.0F };

    float closest { 0.0F };
    kernel::geometry::Hit hit;

    /** Where a figured search keeps the hits on a figure's parts. Any other holds nothing. **/
    std::conditional_t<Figured, kernel::geometry::figure::Front, std::monostate> front {};

    /** A hit on a primitive the chain places, at a distance and a position on the primitive. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the primitive, then the distance
    kernel::geometry::Hit hitOn(std::uint32_t primitive, float distance, const glm::vec2 & uv) const {
        kernel::geometry::Hit out;
        out.distance = distance;
        out.primitive = primitive;
        out.uv = uv;
        out.time = time;
        out.depth = chain.depth;
        for (std::uint32_t level = 0; level < kernel::geometry::kInstanceDepth; ++level) {
            out.instances[level] = chain.instances[level];
        }
        return out;
    }

    /**
     * Whether a hit counts. One on a solid surface does, and the filter decides the rest. A figured
     * search gives one on a figure's part to the front, and does not count it.
     **/
    bool counts(const kernel::geometry::Hit & candidate) {
        if constexpr (Figured) {
            if (chain.part.placed()) {
                front.offer(chain.part, candidate, [this](const kernel::geometry::Hit & part) {
                    return filter.counts(part);
                });
                return false;
            }
        }
        return !chain.cutOut || filter.counts(candidate);
    }
};

};  // namespace v3d::moya::device::cpu::internal
