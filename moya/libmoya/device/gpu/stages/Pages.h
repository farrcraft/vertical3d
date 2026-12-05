/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// A GPU's texel reads from its pool of pages. Compiled by a GPU's compiler alone.

#include <moya/libmoya/device/gpu/stages/Vendor.h>

#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/texture/Texture.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::moya::device::gpu::stages {

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the texture, its level, then the texel
MOYA_KERNEL inline glm::vec4 Textures::texel(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row) const {
    const kernel::texture::Texture & held = catalog.textures[texture];
    const std::uint32_t across = (held.widthAt(level) + kPageSide - 1U) / kPageSide;
    const std::uint32_t page = firsts[levels[texture] + level] + ((row / kPageSide) * across) + (column / kPageSide);
    const std::uint32_t slot = pages[page];
    if (slot == kNotHeld) {
        std::uint32_t & word = requested[page / 32U];
        const std::uint32_t bit = 1U << (page % 32U);
        // a word another item has marked already needs no atomic
        if ((word & bit) == 0U) {
            atomicOr(&word, bit);
        }
        if (missed != nullptr) {
            *missed = 1U;
        }
        return glm::vec4 { 0.0F };
    }
    // every item of a run writes the same number, so a race leaves it right
    if (read[slot] != run) {
        read[slot] = run;
    }
    return pool[(slot * kPageTexels) + ((row % kPageSide) * kPageSide) + (column % kPageSide)];
}

};  // namespace v3d::moya::device::gpu::stages
