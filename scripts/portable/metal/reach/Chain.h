/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>

#include <cstdint>

namespace v3d::trial {

/** How many links a chain has, and how many of them one walk follows. **/
constexpr int kChainLinks = 4096;
constexpr int kChainSteps = 64;

/**
 * A chain of places, each of which names the next, with a value at each. A walk along it does
 * little but read through kernel::Array, so it shows the most that a slower read can cost.
 **/
struct Chain {
    v3d::moya::kernel::Array<const std::uint32_t> links;
    v3d::moya::kernel::Array<const float> values;

    /** The sum of the values that a walk from a place reads. **/
    float sumFrom(std::uint32_t place) const {
        float sum = 0.0F;
        for (int step = 0; step < kChainSteps; ++step) {
            sum += values[place];
            place = links[place];
        }
        return sum;
    }
};

};  // namespace v3d::trial
