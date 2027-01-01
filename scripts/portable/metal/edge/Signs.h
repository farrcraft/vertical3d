/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <scripts/portable/metal/edge/Crossing.h>

#include <cmath>
#include <cstdint>

namespace v3d::trial {

/**
 * What a device makes of the edge functions of one triangle or of two, by three ways of computing
 * them. Each holds a sign in two bits for each function, from the lowest.
 **/
struct Signs {
    /** In single precision alone. **/
    std::uint32_t single;
    /** By pairs of floats alone. **/
    std::uint32_t paired;
    /** In single precision, and again by pairs where one of a triangle's three is zero. **/
    std::uint32_t retried;

    /**
     * a * b - c * d with the sign of its exact value, in floats alone. A fused multiply and add
     * gives what each product lost to rounding. The difference of the two losses is held with its
     * own loss, which decides the sign where the rest cancels. It needs strict arithmetic, and
     * products whose losses do not underflow.
     **/
    static inline float pairedDifference(float a, float b, float c, float d) {
        const float first = a * b;
        const float firstLoss = std::fma(a, b, -first);
        const float second = c * d;
        const float secondLoss = std::fma(c, d, -second);
        const float high = first - second;
        const float low = firstLoss - secondLoss;
        const float part = low - firstLoss;
        const float lowLoss = (firstLoss - (low - part)) - (secondLoss + part);
        return (high + low) + lowLoss;
    }

    /** Two bits for a value's sign: none for zero, the first below it, and the second above. **/
    static inline std::uint32_t signOf(float value) {
        if (value < 0.0F) {
            return 1U;
        }
        return value > 0.0F ? 2U : 0U;
    }

    /** The signs of one triangle's three functions. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - a triangle's three points, in order
    static inline Signs triangle(float ax, float ay, float bx, float by, float cx, float cy) {
        const float u = (cx * by) - (cy * bx);
        const float v = (ax * cy) - (ay * cx);
        const float w = (bx * ay) - (by * ax);
        Signs out;
        out.single = signOf(u) | (signOf(v) << 2U) | (signOf(w) << 4U);
        out.paired = signOf(pairedDifference(cx, by, cy, bx)) | (signOf(pairedDifference(ax, cy, ay, cx)) << 2U) |
            (signOf(pairedDifference(bx, ay, by, ax)) << 4U);
        out.retried = u == 0.0F || v == 0.0F || w == 0.0F ? out.paired : out.single;
        return out;
    }

    /** The signs of the six functions of the two triangles that share an edge. **/
    static inline Signs at(const Crossing & crossing) {
        const Signs left = triangle(crossing.a[0], crossing.a[1], crossing.b[0], crossing.b[1], crossing.left[0], crossing.left[1]);
        const Signs right = triangle(crossing.b[0], crossing.b[1], crossing.a[0], crossing.a[1], crossing.right[0], crossing.right[1]);
        Signs out;
        out.single = left.single | (right.single << 6U);
        out.paired = left.paired | (right.paired << 6U);
        out.retried = left.retried | (right.retried << 6U);
        return out;
    }
};

};  // namespace v3d::trial
