/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The program the texture cases launch, compiled by nvcc to OptiX-IR and never by the host's
// compiler. Each item makes one lookup through the GPU layer's pool of pages.

#include <moya/libmoya/device/cuda/Program.h>
#include <moya/libmoya/device/gpu/stages/Entry.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/device/gpu/stages/Vendor.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/texture/Lookup.h>
#include <moya/libmoya/kernel/texture/Pages.h>
#include <moya/tests/support/gpu/programs/Lookups.h>

#include <cstdint>

#include <glm/vec4.hpp>

/** Makes the lookup each item names, one to a pixel along x. **/
MOYA_CUDA_PROGRAM(moya_lookups) {
    const v3d::moya::tracing::lookups::Lookups & params = v3d::moya::device::cuda::launched<v3d::moya::tracing::lookups::Lookups>();
    v3d::moya::kernel::Item at;
    if (!v3d::moya::device::gpu::stages::item(v3d::moya::device::cuda::region(), at) || at.x >= params.items.size) {
        return;
    }
    const std::uint32_t index = params.items[at.x];
    const v3d::moya::tracing::lookups::Lookup & lookup = params.lookups[index];
    std::uint32_t missed = 0;
    v3d::moya::device::gpu::stages::Textures textures = params.textures;
    textures.missed = &missed;
    params.read[index] = v3d::moya::kernel::texture::lookup(textures, lookup.image, lookup.uv, lookup.footprint, lookup.sampling, glm::vec4 { -1.0F });
    params.missed[index] = missed;
}
