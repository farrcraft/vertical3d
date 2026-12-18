/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Texture.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::moya::kernel::texture {

/** The side of a page of a GPU's textures, in texels. **/
inline constexpr std::uint32_t kPageSide = 64;

/** The texels one slot of the pool holds: a page's rows, each kPageSide texels apart. **/
inline constexpr std::uint32_t kPageTexels = kPageSide * kPageSide;

/** The slot of a page the pool does not hold. **/
inline constexpr std::uint32_t kNotHeld = 0xffffffffU;

/**
 * A GPU's textures: the catalog, and pages of the textures' levels held in a pool in the GPU's
 * memory. A page is kPageSide texels square, counted from its level's top left, and is cut short
 * at the level's right and bottom edges.
 *
 * A texel whose page the pool holds is read from it. A texel whose page the pool does not hold
 * reads as zero. Its page is marked requested and the item's missed flag is set, so the item's
 * work is thrown away and run again once the host has loaded the page. A texel an item keeps is
 * therefore the file's, whatever the pool holds.
 *
 * - levels holds each texture's first entry among firsts, and firsts holds the first page of each
 *   of its levels, in order. A level's pages run row after row from its top.
 * - pages holds the slot of the pool each page is in, or kNotHeld.
 * - requested holds a bit for each page a lookup needed and did not find, 32 pages to a word.
 * - read holds, for each slot, the last run that read it, which a run's own number marks.
 * - missed is the item's own flag, which a kernel points at before it reads a texel.
 *
 * Only a GPU's compiler builds texel(), which marks a request through the GPU's atomicOr. A HIP
 * source includes HIP's runtime before this header, and nvcc and LLVM's Clang declare it for CUDA
 * themselves. The host fills the pages and passes them to a kernel, and never calls texel().
 **/
struct Pages {
    Catalog catalog;
    Array<std::uint32_t> levels;
    Array<std::uint32_t> firsts;
    Array<std::uint32_t> pages;
    Array<glm::vec4> pool;
    Array<std::uint32_t> requested;
    Array<std::uint32_t> read;
    std::uint32_t run { 0 };
    std::uint32_t * missed { nullptr };

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the texture, its level, then the texel
    MOYA_KERNEL glm::vec4 texel(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row) const;
};

#if defined(__CUDACC__) || defined(__HIP__)

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the texture, its level, then the texel
MOYA_KERNEL inline glm::vec4 Pages::texel(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row) const {
    const Texture & held = catalog.textures[texture];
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

#endif

};  // namespace v3d::moya::kernel::texture
