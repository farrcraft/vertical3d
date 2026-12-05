/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::kernel::film {

/** The floats of a picture resolve() writes for each pixel: a colour's three. **/
inline constexpr std::uint32_t kResolvedFloats = 3;

/** A picture of three floats of each pixel of a film, resolved as resolved() reads them. **/
struct Resolving {
    Pixels film;

    /** Where the picture's first float lies in a pixel of the film. **/
    std::uint32_t offset { 0 };

    /** Whether the picture's floats are weighted means. **/
    bool mean { true };

    /** The picture, kResolvedFloats floats a pixel, row by row from the top left. **/
    Array<float> to;
};

/**
 * A float of a pixel of a film as it is read. A weighted mean is divided by the pixel's sum of
 * weights, and is zero when that sum is zero. Any other float is read as it is held where a sample
 * reached the pixel, and is zero where none did.
 *
 * @param pixel the pixel's first float
 * @param stride the floats each pixel of the film holds, as Pixels holds them
 * @param at the float's place in the pixel
 * @param mean whether the float is a weighted mean
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the stride, then the place
MOYA_KERNEL inline float resolved(const float * pixel, std::uint32_t stride, std::uint32_t at, bool mean) {
    if (mean) {
        const float weight = pixel[stride - 1U];
        return weight != 0.0F ? pixel[at] / weight : 0.0F;
    }
    const float samples = pixel[stride - kTailFloats + kHalfFloats];
    return samples != 0.0F ? pixel[at] : 0.0F;
}

/** Writes a pixel's three floats of the picture. **/
MOYA_KERNEL inline void resolve(const Resolving & params, Item item) {
    const float * const pixel = params.film.at(item);
    const std::uint32_t first = ((item.y * params.film.width) + item.x) * kResolvedFloats;
    for (std::uint32_t i = 0; i < kResolvedFloats; ++i) {
        params.to[first + i] = resolved(pixel, params.film.stride, params.offset + i, params.mean);
    }
}

};  // namespace v3d::moya::kernel::film
