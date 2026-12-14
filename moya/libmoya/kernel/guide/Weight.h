/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>

#include <cmath>
#include <cstdint>

namespace v3d::moya::kernel::guide {

/** The integer a training sample's weight of one adds to a cell: weights are counted in 2^-20. **/
inline constexpr float kWeightUnit = 1048576.0F;

/**
 * The largest weight one training sample adds. A larger one is held to it, so that a cell's sum
 * stays far below the largest 64-bit integer: 2^16 samples at this weight fill a cell.
 **/
inline constexpr float kLargestWeight = 268435456.0F;

/**
 * The integer a training sample of a weight adds to its cell. Zero for a weight that is not more
 * than zero, which a NaN is not.
 **/
MOYA_KERNEL inline std::uint64_t fixedWeight(float weight) {
    if (!(weight > 0.0F)) {
        return 0U;
    }
    return static_cast<std::uint64_t>(std::fmin(weight, kLargestWeight) * kWeightUnit);
}

};  // namespace v3d::moya::kernel::guide
