/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Catalog.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::moya::device::gpu::stages {

/** The side of a page of a GPU's textures, in texels. **/
inline constexpr std::uint32_t kPageSide = 64;

/** The texels one slot of the pool holds: a page's rows, each kPageSide texels apart. **/
inline constexpr std::uint32_t kPageTexels = kPageSide * kPageSide;

/** The slot of a page the pool does not hold. **/
inline constexpr std::uint32_t kNotHeld = 0xffffffffU;

/**
 * A GPU's texture access: the catalog, and pages of the textures' levels held in a pool in the
 * GPU's memory. A page is kPageSide texels square, counted from its level's top left, and is cut
 * short at the level's right and bottom edges.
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
 * On CUDA it runs a program's groups of OSL shaders too, each a direct callable of the pipeline
 * that groups names. An access given no groups runs none, and each group gives its outputs'
 * defaults, as every group does on HIP.
 *
 * Only a GPU's compiler builds texel() and shade(). libmoya fills the access and passes it to a
 * kernel, and never calls either.
 **/
struct Textures {
    kernel::texture::Catalog catalog;
    kernel::Array<std::uint32_t> levels;
    kernel::Array<std::uint32_t> firsts;
    kernel::Array<std::uint32_t> pages;
    kernel::Array<glm::vec4> pool;
    kernel::Array<std::uint32_t> requested;
    kernel::Array<std::uint32_t> read;
    std::uint32_t run { 0 };
    std::uint32_t * missed { nullptr };

    /** The groups of OSL shaders the pipeline runs, in the GPU's memory, or null. **/
    const kernel::osl::Groups * groups { nullptr };

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the texture, its level, then the texel
    MOYA_KERNEL glm::vec4 texel(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row) const;

#if defined(__CUDACC__) && !defined(__HIP__)
    /**
     * Runs the group of a number at a shading point of the surfaces, from count floats of its
     * inputs, and writes size floats of its outputs to out, a group of closures' flattened after
     * them. Gives whether it ran: never for a group the groups do not hold, or that does not run
     * from those inputs into those outputs.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the inputs, then the outputs
    MOYA_KERNEL bool shade(std::uint32_t group, const kernel::surface::Surfaces & surfaces, const kernel::surface::ShadingPoint & point,
        const float * inputs, std::uint32_t count, float * out, std::uint32_t size) const;
#endif
};

};  // namespace v3d::moya::device::gpu::stages
