/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/integrate/Event.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cstdint>

namespace v3d::moya::kernel::integrate::shadow {

/**
 * What the scatterers at a light sample's point send towards the light, in their order. Only
 * those that send anything are held.
 **/
struct Sent {
    /**
     * What one scatterer sends: its projected value, its density, and the event its light is
     * gathered after.
     **/
    struct Part {
        spectrum::SampledSpectrum projected { 0.0F };
        float density { 0.0F };
        Event event;
    };

    Part parts[bsdf::kMostClosures];
    std::uint32_t count { 0 };
};

};  // namespace v3d::moya::kernel::integrate::shadow
