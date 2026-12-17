/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/surface/TextureFootprint.h>
#include <moya/libmoya/kernel/texture/Sampling.h>

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::tracing::lookups {

/** One texture lookup: the image it reads, where, over what footprint, and how it samples. **/
struct Lookup {
    std::uint32_t image { 0 };
    glm::vec2 uv { 0.0F };
    v3d::moya::kernel::surface::TextureFootprint footprint;
    v3d::moya::kernel::texture::Sampling sampling;
};

/**
 * Lookups made through a GPU's pool of texture pages. Each item makes the lookup items names,
 * and writes what it read and whether it missed at that lookup's place, with a fallback of minus
 * one.
 **/
struct Lookups {
    v3d::moya::device::gpu::stages::Textures textures;
    v3d::moya::kernel::Array<Lookup> lookups;
    v3d::moya::kernel::Array<std::uint32_t> items;
    v3d::moya::kernel::Array<glm::vec4> read;
    v3d::moya::kernel::Array<std::uint32_t> missed;
};

};  // namespace v3d::moya::tracing::lookups
