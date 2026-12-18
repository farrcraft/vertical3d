/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Tally.h>
#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::moya::device::cpu {

/**
 * The CPU's texture access, adding the ticks each material's program and each texture lookup
 * takes to one pixel's tally, as Profiled adds its traversal's.
 *
 * Only the CPU's libraries define started() and finished().
 **/
struct ProfiledTextures {
    kernel::texture::Catalog catalog;
    Textures textures;
    Tally * tally { nullptr };

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the texture, its level, then the texel
    glm::vec4 texel(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row) const {
        return textures.texel(texture, level, column, row);
    }

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the inputs, then the outputs
    bool shade(std::uint32_t group, const kernel::surface::Surfaces & surfaces, const kernel::surface::ShadingPoint & point, const float * inputs,
        std::uint32_t count, float * out, std::uint32_t size) const {
        return textures.shade(group, surfaces, point, inputs, count, out, size);
    }

    static std::uint64_t started();
    void finished(kernel::texture::Work work, std::uint64_t mark) const;
};

};  // namespace v3d::moya::device::cpu
