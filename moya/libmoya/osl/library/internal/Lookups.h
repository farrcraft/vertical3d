/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// A shader's texture() as moya reads it: its options as a lookup, and the result it writes of a
// texel. moya_osl compiles it for the CPU, and LLVM's Clang compiles it as CUDA into moya's
// services, so both read a texture alike.

#include <OSL/hashes.h>
#include <OSL/oslconfig.h>
#include <OpenImageIO/texture.h>
#include <OpenImageIO/typedesc.h>

#include <moya/libmoya/kernel/osl/Texture.h>
#include <moya/libmoya/osl/library/Shape.h>

#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library::internal {

/** The channels a texel is read as. **/
inline constexpr int kTexelChannels = 4;

/**
 * How a lookup reads beyond the edge along an axis, from OpenImageIO's wrap mode. `black` and
 * `default` read as Black, `periodic` and its variants as Periodic, and `clamp` and `mirror` as
 * theirs.
 **/
OSL_HOSTDEVICE inline kernel::osl::Wrap wrapOf(OIIO::Tex::Wrap wrap) {
    switch (wrap) {
        case OIIO::Tex::Wrap::Clamp:
            return kernel::osl::Wrap::Clamp;
        case OIIO::Tex::Wrap::Periodic:
        case OIIO::Tex::Wrap::PeriodicPow2:
        case OIIO::Tex::Wrap::PeriodicSharedBorder:
            return kernel::osl::Wrap::Periodic;
        case OIIO::Tex::Wrap::Mirror:
            return kernel::osl::Wrap::Mirror;
        default:
            return kernel::osl::Wrap::Black;
    }
}

/**
 * The lookup texture() asks for at s and t, over the footprint of their changes along x and y
 * scaled by the options' widths. `closest` reads the first level's texel, and every other
 * interpolation filters.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OSL's coordinate and its changes
OSL_HOSTDEVICE inline kernel::osl::Lookup lookupOf(const OSL::TextureOpt & options, float s, float t, float dsdx, float dtdx, float dsdy, float dtdy) {
    return kernel::osl::Lookup { .s = s,
        .t = t,
        .dsdx = dsdx * options.swidth,
        .dtdx = dtdx * options.twidth,
        .dsdy = dsdy * options.swidth,
        .dtdy = dtdy * options.twidth,
        .swrap = wrapOf(options.swrap),
        .twrap = wrapOf(options.twrap),
        .closest = options.interpmode == OIIO::Tex::InterpMode::Closest ? 1U : 0U };
}

/**
 * Writes a lookup that read nothing: the missing colour where there is one, and the fill.
 *
 * @return whether the options give a missing colour
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the result, then its derivatives
OSL_HOSTDEVICE inline bool missing(const OSL::TextureOpt & options, int nchannels, float * result, float * dresultds, float * dresultdt) {
    for (int i = 0; i < nchannels; ++i) {
        result[i] = options.missingcolor != nullptr ? options.missingcolor[i] : options.fill;
        if (dresultds != nullptr) {
            dresultds[i] = 0.0F;
            dresultdt[i] = 0.0F;
        }
    }
    return options.missingcolor != nullptr;
}

/**
 * Writes nchannels of a texel from the options' first channel. A channel past those the texture
 * holds is the fill, and the result has no derivatives.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the result, then its derivatives
OSL_HOSTDEVICE inline void written(const OSL::TextureOpt & options, const float (&texel)[kTexelChannels], std::uint32_t channels, int nchannels, float * result,
    float * dresultds, float * dresultdt) {
    for (int i = 0; i < nchannels; ++i) {
        const int channel = options.firstchannel + i;
        const bool held = channel >= 0 && channel < kTexelChannels && static_cast<std::uint32_t>(channel) < channels;
        result[i] = held ? texel[channel] : options.fill;
        if (dresultds != nullptr) {
            dresultds[i] = 0.0F;
            dresultdt[i] = 0.0F;
        }
    }
}

/** Writes count integers a byte at a time, since OSL gives a symbol's pointer no alignment. **/
OSL_HOSTDEVICE inline void integers(void * data, const int * values, std::size_t count) {
    const auto * from = reinterpret_cast<const unsigned char *>(values);
    auto * to = static_cast<unsigned char *>(data);
    for (std::size_t i = 0; i < count * sizeof(int); ++i) {
        to[i] = from[i];
    }
}

/**
 * Writes what gettextureinfo() asks of a texture's shape, by the hash of what it asks for:
 * `exists`, `channels` and `resolution`. A texture not held exists as 0 and gives nothing else,
 * and a UDIM image asked of with no coordinate gives nothing but `exists`.
 *
 * @return false for what it does not give
 **/
OSL_HOSTDEVICE inline bool info(bool held, const Shape & shape, std::uint64_t dataname, const OSL::TypeDesc & datatype, void * data) {
    constexpr std::uint64_t kExists = OSL::strhash("exists");
    constexpr std::uint64_t kChannels = OSL::strhash("channels");
    constexpr std::uint64_t kResolution = OSL::strhash("resolution");
    if (dataname == kExists && datatype == OSL::TypeInt) {
        const int exists = held ? 1 : 0;
        integers(data, &exists, 1U);
        return true;
    }
    if (!held || shape.udim != 0U) {
        return false;
    }
    if (dataname == kChannels && datatype == OSL::TypeInt) {
        const auto channels = static_cast<int>(shape.channels);
        integers(data, &channels, 1U);
        return true;
    }
    if (dataname == kResolution && datatype.basetype == OSL::TypeDesc::INT && datatype.aggregate == 1 &&
        (datatype.arraylen == 2 || datatype.arraylen == 3)) {
        // a texture of two dimensions is one texel deep
        const int resolution[3] { static_cast<int>(shape.width), static_cast<int>(shape.height), 1 };
        integers(data, resolution, static_cast<std::size_t>(datatype.arraylen));
        return true;
    }
    return false;
}

};  // namespace v3d::moya::osl::library::internal
