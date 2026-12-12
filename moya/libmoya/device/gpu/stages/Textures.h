/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Pages.h>

#include <cstdint>

namespace v3d::moya::device::gpu::stages {

/**
 * A GPU's texture access: the pages of its textures, as kernel::texture::Pages reads them.
 *
 * On CUDA it runs a program's groups of OSL shaders too, each a direct callable of the pipeline
 * that groups names. An access given no groups runs none, and each group gives its outputs'
 * defaults, as every group does on HIP. A group's texture() reads the access's pages.
 *
 * Only a GPU's compiler builds shade(). libmoya fills the access and passes it to a kernel, and
 * never calls it.
 **/
struct Textures : kernel::texture::Pages {
    /** The groups of OSL shaders the pipeline runs, in the GPU's memory, or null. **/
    const kernel::osl::Groups * groups { nullptr };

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
