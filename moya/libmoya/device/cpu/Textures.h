/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Catalog.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::moya::device::cpu {

/**
 * The CPU's texture access: the catalog, and a host function that reads one texel through the
 * host's tile cache, loading the tile when the cache does not hold it. The host function never
 * throws. A texel it cannot read is zero, and the host reports it after the render.
 * libmoya fills both and passes them to a library's entry point. The function is libmoya's, so a
 * library calls it by its address and compiles none of it.
 *
 * It runs a program's groups of OSL shaders the same way, through a host function that runs a
 * group at a shading point. An access given no such function runs none, and each group gives its
 * outputs' defaults.
 **/
struct Textures {
    kernel::texture::Catalog catalog;

    /** What fetch reads through: the host's cache. **/
    void * cache { nullptr };

    /** Writes a texel's four channels to out, as kernel::texture::expanded() gives them. **/
    void (*fetch)(void * cache, std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row, float * out) noexcept { nullptr };

    /** What run reads through: the host's groups of OSL shaders. **/
    const void * groups { nullptr };

    /**
     * Runs the group of a number at a shading point of the surfaces, from count floats of its
     * inputs, and writes size floats of its outputs to out. Returns 1 when the group runs, and 0,
     * writing nothing, when it does not.
     **/
    std::uint32_t (*run)(const void * groups, std::uint32_t group, const kernel::surface::Surfaces * surfaces, const kernel::surface::ShadingPoint * point,
        const float * inputs, std::uint32_t count, float * out, std::uint32_t size) noexcept { nullptr };

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the texture, its level, then the texel
    glm::vec4 texel(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row) const {
        float out[4] {};
        fetch(cache, texture, level, column, row, out);
        return glm::vec4 { out[0], out[1], out[2], out[3] };
    }

    /** Runs a group as run says, and gives whether it ran: never, when there is no run. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the inputs, then the outputs
    bool shade(std::uint32_t group, const kernel::surface::Surfaces & surfaces, const kernel::surface::ShadingPoint & point, const float * inputs,
        std::uint32_t count, float * out, std::uint32_t size) const {
        return run != nullptr && run(groups, group, &surfaces, &point, inputs, count, out, size) != 0U;
    }
};

};  // namespace v3d::moya::device::cpu
