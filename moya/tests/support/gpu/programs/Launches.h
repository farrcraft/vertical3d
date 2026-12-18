/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::tracing::launches {

/** A count of how often each pixel ran, one per pixel in rows. **/
struct Counts {
    v3d::moya::kernel::Array<std::uint32_t> counts;
    std::uint32_t width { 0 };
};

/** A hash of each pixel's own coordinates, written to that pixel alone. **/
struct Hashes {
    v3d::moya::kernel::Array<std::uint32_t> hashes;
    std::uint32_t width { 0 };
};

/**
 * What a direct callable gives each pixel: the callable of a place among the pipeline's is given
 * the pixel's index in rows, and its answer is written to that pixel alone.
 **/
struct Calls {
    v3d::moya::kernel::Array<std::uint32_t> answers;
    std::uint32_t width { 0 };
    std::uint32_t callable { 0 };
};

/** The hash of a pixel, computed alike on the host and the GPU. **/
MOYA_KERNEL inline std::uint32_t hashOf(v3d::moya::kernel::Item item) {
    std::uint32_t mixed = (item.x * 0x9E3779B1U) ^ (item.y + 0x7F4A7C15U);
    mixed ^= mixed >> 16;
    mixed *= 0x85EBCA6BU;
    mixed ^= mixed >> 13;
    return mixed;
}

};  // namespace v3d::moya::tracing::launches
