/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/Sobol.h>

#include <cmath>
#include <cstdint>

namespace v3d::moya::kernel::sample {

/**
 * One of a list of entries picked by a number of [0, 1), each with its chance. The chances add up
 * to one, give or take rounding. An entry of no chance is never picked, and the last entry of any
 * chance takes what rounding leaves over. index is the list's count where no entry has any
 * chance. stretched is the number stretched over the picked entry's share.
 **/
struct Pick {
    std::uint32_t index { 0 };
    float chance { 0.0F };
    float stretched { 0.0F };

    /**
     * A number of [0, 1) that fell in a share of that range, from below up to below plus chance,
     * stretched over [0, 1) again so it can be drawn from once more. It stays below one.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the number, then the share
    MOYA_KERNEL static float stretch(float u, float below, float chance) {
        return std::fmin(std::fmax((u - below) / chance, 0.0F), kOneMinusEpsilon);
    }

    /** The entry of count chances that u picks. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the count, then the number
    MOYA_KERNEL static Pick of(const float * chances, std::uint32_t count, float u) {
        Pick out { .index = count };
        float below = 0.0F;
        float before = 0.0F;
        for (std::uint32_t i = 0; i < count; ++i) {
            if (chances[i] > 0.0F) {
                out.index = i;
                before = below;
                if (u < below + chances[i]) {
                    break;
                }
            }
            below += chances[i];
        }
        if (out.index < count) {
            out.chance = chances[out.index];
            out.stretched = stretch(u, before, out.chance);
        }
        return out;
    }
};

};  // namespace v3d::moya::kernel::sample
