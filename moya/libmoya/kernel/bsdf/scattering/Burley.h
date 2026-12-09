/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Drawn.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/scattering/Compensation.h>
#include <moya/libmoya/kernel/bsdf/scattering/Diffuse.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * The diffuse reflection of Disney's principled model, after Burley, as MaterialX's
 * burley_diffuse_bsdf gives it, in a frame whose z is the shading normal. It reflects on the side
 * light leaves towards, on either side. The closure's colour is its reflectance, and its
 * roughness runs from zero to one.
 *
 * - **Its value** is the reflectance over pi, times Schlick's factor from one towards F90 at each
 *   direction's cosine. F90 is one half plus twice the roughness times the square of the cosine
 *   between incoming and the half vector. A smooth lobe darkens towards grazing, and a rough one
 *   brightens there. It is the same with the two directions swapped.
 * - **It does not keep its energy.** Its albedo at a cosine is MaterialX's fit of it, which lies
 *   below one for a smooth lobe and may pass one for a rough one at grazing.
 * - **A sample** draws by the cosine.
 **/
struct Burley {
    /** The value for two directions, before the closure's weight. **/
    MOYA_KERNEL static spectrum::SampledSpectrum evaluate(const Closure & closure, const Shared & /*shared*/, glm::vec3 outgoing, glm::vec3 incoming) {
        if (!(outgoing.z * incoming.z > 0.0F)) {
            return spectrum::SampledSpectrum(0.0F);
        }
        Compensation::upward(outgoing, incoming);
        return closure.colour * (shape(outgoing, incoming, closure.roughness) * kInversePi);
    }

    /** The density sample() draws incoming with, for outgoing: by the cosine. **/
    MOYA_KERNEL static float density(const Closure & /*closure*/, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return Diffuse::density(outgoing, incoming);
    }

    /** A direction light comes in from, on outgoing's side, drawn by the cosine. **/
    MOYA_KERNEL static Drawn sample(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec2 & u, float /*choice*/) {
        return Drawn { Diffuse::sample(outgoing, u), closure.lobe(false) };
    }

    /** The kind of bounce between two directions. **/
    MOYA_KERNEL static Lobe lobe(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return closure.lobe(outgoing.z * incoming.z < 0.0F);
    }

    /** What it reflects at each wavelength, by which a BSDF estimates its albedo: its colour. **/
    MOYA_KERNEL static spectrum::SampledSpectrum reflects(const Closure & closure, const Shared & /*shared*/) {
        return closure.colour;
    }

    /**
     * The factor the reflectance over pi is scaled by, for two directions above the surface:
     * Schlick's factor from one towards F90 at each of their cosines.
     **/
    MOYA_KERNEL static float shape(const glm::vec3 & outgoing, const glm::vec3 & incoming, float roughness) {
        const glm::vec3 half = outgoing + incoming;
        const float length = glm::length(half);
        const float across = length > 0.0F ? glm::dot(incoming, half) / length : 0.0F;
        const float grazing = 0.5F + (2.0F * std::fmin(std::fmax(roughness, 0.0F), 1.0F) * across * across);
        return towards(outgoing.z, grazing) * towards(incoming.z, grazing);
    }

    /**
     * Its albedo, white, at a cosine and a roughness: MaterialX's fit. A smooth lobe's is
     * 0.97619 less 0.488095 times the fifth power of one less the cosine, and a rough one's a
     * cubic in the cosine. Between them it is mixed by the roughness.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cosine, then the roughness
    MOYA_KERNEL static float albedo(float cosine, float roughness) {
        const float x = std::fmin(std::fmax(cosine, 0.0F), 1.0F);
        const float rest = 1.0F - x;
        const float smooth = 0.97619F - (0.488095F * rest * rest * rest * rest * rest);
        const float rough = 1.55754F + ((-2.02221F + ((2.56283F - (1.06244F * x)) * x)) * x);
        const float held = std::fmin(std::fmax(roughness, 0.0F), 1.0F);
        return smooth + ((rough - smooth) * held);
    }

 private:
    /** Schlick's factor at a cosine, from one at normal incidence towards a value at grazing. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cosine, then the grazing value
    MOYA_KERNEL static float towards(float cosine, float grazing) {
        const float rest = 1.0F - std::fmin(std::fmax(cosine, 0.0F), 1.0F);
        const float squared = rest * rest;
        return 1.0F + ((grazing - 1.0F) * squared * squared * rest);
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
