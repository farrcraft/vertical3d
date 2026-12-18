/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cmath>

namespace v3d::moya::kernel::bsdf::reflectance {

/**
 * The generalised Schlick Fresnel factor MaterialX's generalized_schlick_bsdf names: the
 * reflectance at normal incidence, mixed towards the reflectance at grazing by one less the
 * cosine to the power of the exponent. An exponent of five is Schlick's own. Each wavelength is
 * its own.
 **/
struct GeneralSchlick {
    spectrum::SampledSpectrum normal { 1.0F };
    spectrum::SampledSpectrum grazing { 1.0F };
    float exponent { 5.0F };  // NOLINT(readability-magic-numbers) - Schlick's own

    /** The factor at a cosine between zero and one, held to [0, 1]. **/
    MOYA_KERNEL spectrum::SampledSpectrum operator()(float cosine) const {
        const float clamped = std::fmin(std::fmax(cosine, 0.0F), 1.0F);
        const float mixed = std::pow(1.0F - clamped, std::fmax(exponent, 0.0F));
        spectrum::SampledSpectrum out;
        for (int i = 0; i < spectrum::kSamples; ++i) {
            const float value = normal[i] + ((grazing[i] - normal[i]) * mixed);
            out[i] = std::fmin(std::fmax(value, 0.0F), 1.0F);
        }
        return out;
    }

    /**
     * The factor's mean over the hemisphere, weighted by the cosine: twice its integral times the
     * cosine. The mix's part integrates to two over the exponent plus one, times the exponent plus
     * two.
     **/
    MOYA_KERNEL spectrum::SampledSpectrum average() const {
        const float power = std::fmax(exponent, 0.0F);
        const float share = 2.0F / ((power + 1.0F) * (power + 2.0F));
        spectrum::SampledSpectrum out;
        for (int i = 0; i < spectrum::kSamples; ++i) {
            const float value = normal[i] + ((grazing[i] - normal[i]) * share);
            out[i] = std::fmin(std::fmax(value, 0.0F), 1.0F);
        }
        return out;
    }
};

};  // namespace v3d::moya::kernel::bsdf::reflectance
