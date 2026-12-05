/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/film/Combine.h>
#include <moya/libmoya/kernel/integrate/FirstHit.h>

#include <array>
#include <cstdint>
#include <string_view>

namespace v3d::moya::channel {

/** The names of the guides a render that denoises adds when the scene names none of its own. **/
inline constexpr std::string_view kDenoiseAlbedo = "denoiseAlbedo";
inline constexpr std::string_view kDenoiseNormal = "denoiseNormal";

/**
 * A value a raw channel collects where its path meets the scene, by its source name.
 *
 * - reading is what the path tracer reads for it.
 * - components is how many floats it holds. A channel of any other count is not filled.
 * - combine is how a pixel combines its samples when the channel's filter names no combine.
 * - guide is the channel a render that denoises adds to hold it when the scene names none of its
 *   own, and is empty for a value that guides no denoiser. A guide is read where a path first
 *   meets a surface that is not mostly a mirror or smooth glass.
 **/
struct Raw {
    std::string_view name;
    kernel::integrate::Reading reading;
    std::uint32_t components;
    kernel::film::Combine combine;
    std::string_view guide;
};

/** Every raw value. A primvar's value is not one, since a primvar channel names its primvar. **/
inline constexpr std::array kRaws {
    Raw { .name = "depth", .reading = kernel::integrate::Reading::Depth, .components = 1U, .combine = kernel::film::Combine::Closest, .guide = {} },
    Raw { .name = "position", .reading = kernel::integrate::Reading::Position, .components = 3U, .combine = kernel::film::Combine::Closest, .guide = {} },
    Raw { .name = "normal", .reading = kernel::integrate::Reading::Normal, .components = 3U, .combine = kernel::film::Combine::Mean, .guide = {} },
    Raw { .name = "st", .reading = kernel::integrate::Reading::Texture, .components = 2U, .combine = kernel::film::Combine::Mean, .guide = {} },
    Raw { .name = "instance", .reading = kernel::integrate::Reading::Instance, .components = 1U, .combine = kernel::film::Combine::Closest, .guide = {} },
    Raw { .name = "face", .reading = kernel::integrate::Reading::Face, .components = 1U, .combine = kernel::film::Combine::Closest, .guide = {} },
    Raw { .name = "motion", .reading = kernel::integrate::Reading::Motion, .components = 2U, .combine = kernel::film::Combine::Mean, .guide = {} },
    Raw { .name = "albedo", .reading = kernel::integrate::Reading::Albedo, .components = 3U, .combine = kernel::film::Combine::Mean, .guide = kDenoiseAlbedo },
    Raw { .name = "denoisingNormal",
        .reading = kernel::integrate::Reading::DenoisingNormal,
        .components = 3U,
        .combine = kernel::film::Combine::Mean,
        .guide = kDenoiseNormal },
};

/** The raw value a channel's source name collects, or nothing for a name that is none. **/
const Raw * rawNamed(std::string_view name);

};  // namespace v3d::moya::channel
