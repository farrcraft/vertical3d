/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Drawn.h>
#include <moya/libmoya/kernel/bsdf/scattering/Compensation.h>
#include <moya/libmoya/kernel/bsdf/scattering/Conductor.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Fresnel.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/scattering/Mirror.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/bsdf/reflectance/ThinFilm.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * A dielectric's reflection alone, as a layer over a base reflects: the specular layer and the
 * coat. It works in a frame whose z is the shading normal, and reflects on whichever side light
 * leaves towards, as though that side faced up. The light it does not reflect is the base's,
 * which the layering scales by one less its albedo.
 *
 * - **A single scattering** is GGX's, by the closure's alphas, times Fresnel's equations at the
 *   angle between outgoing and the microfacet normal, for the closure's index.
 * - **What a single scattering loses** is given back as a conductor's is, its Fresnel factor's mean
 *   being the mean a smooth interface reflects. Both parts are reciprocal.
 * - **The closure's colour tints it**, and a thin film's reflectance at each wavelength is mixed
 *   into its Fresnel factor by the film's weight. The compensation takes no film.
 * - **A sample** draws as a conductor's does.
 **/
struct Specular {
    /** The value for two directions, before the closure's weight. **/
    MOYA_KERNEL static spectrum::SampledSpectrum evaluate(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming) {
        if (!(outgoing.z * incoming.z > 0.0F)) {
            return spectrum::SampledSpectrum(0.0F);
        }
        Compensation::upward(outgoing, incoming);
        const Ggx ggx { closure.alpha };
        const glm::vec3 normal = glm::normalize(outgoing + incoming);
        const spectrum::SampledSpectrum single = fresnel(closure, glm::dot(outgoing, normal), shared.wavelengths) * ggx.reflected(outgoing, incoming);
        const float lost = compensation(shared.albedos, Compensation::alphaOf(closure.alpha), index(closure), outgoing.z, incoming.z);
        return closure.colour * (single + spectrum::SampledSpectrum(lost));
    }

    /** The density sample() draws incoming with, for outgoing: a conductor's. **/
    MOYA_KERNEL static float density(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming) {
        return Conductor::density(closure, shared, outgoing, incoming);
    }

    /** A direction light comes in from, on outgoing's side, drawn as a conductor draws it. **/
    MOYA_KERNEL static Drawn sample(const Closure & closure, const Shared & shared, const glm::vec3 & outgoing, const glm::vec2 & u, float choice) {
        return Conductor::sample(closure, shared, outgoing, u, choice);
    }

    /** What a smooth one reflects of outgoing, along its mirror direction. **/
    MOYA_KERNEL static Singular scatter(const Closure & closure, const Shared & shared, const glm::vec3 & outgoing, float /*choice*/) {
        Singular out;
        out.direction = Mirror::sample(outgoing);
        out.value = closure.colour * fresnel(closure, std::fabs(outgoing.z), shared.wavelengths);
        return out;
    }

    /** The kind of bounce between two directions. **/
    MOYA_KERNEL static Lobe lobe(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return closure.lobe(outgoing.z * incoming.z < 0.0F);
    }

    /**
     * What it reflects at each wavelength, by which a BSDF estimates its albedo: its colour times
     * the mean a smooth interface reflects. The albedo tables hold that mean.
     **/
    MOYA_KERNEL static spectrum::SampledSpectrum reflects(const Closure & closure, const Shared & shared) {
        return closure.colour * (1.0F - shared.albedos.transmittedAt(index(closure)));
    }

    /** Its Fresnel factor at a cosine, at each wavelength, with its film mixed in. **/
    MOYA_KERNEL static spectrum::SampledSpectrum fresnel(const Closure & closure, float cosine, const spectrum::SampledWavelengths & wavelengths) {
        const spectrum::SampledSpectrum bare(reflectance::Fresnel::reflected(cosine, index(closure)));
        if (!closure.filmed()) {
            return bare;
        }
        return bare + ((closure.film.overDielectric(cosine, index(closure), wavelengths) - bare) * closure.filmWeight);
    }

    /**
     * Its albedo, white, at outgoing's cosine, for an alpha and an index: the table's reflection
     * alone, and what the compensation gives back. A layer below it is scaled by one less this.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cosine, the alpha, then the index
    MOYA_KERNEL static float albedo(const Albedos & albedos, float cosine, float alpha, float eta) {
        const float once = albedos.reflectedAt(cosine, alpha, eta);
        const float mean = albedos.averageAt(alpha);
        if (!(mean < 1.0F)) {
            return once;
        }
        return once + ((1.0F - albedos.at(cosine, alpha)) * bounced(albedos, eta, mean));
    }

 private:
    /** The closure's index, no less than one. **/
    MOYA_KERNEL static float index(const Closure & closure) {
        return std::fmax(closure.ior, 1.0F);
    }

    /** The share of what a single scattering loses that the bounces return, for an index. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, then the mean albedo
    MOYA_KERNEL static float bounced(const Albedos & albedos, float eta, float mean) {
        return Compensation::bounced(1.0F - albedos.transmittedAt(eta), mean);
    }

    /** The compensation's value for two cosines above the surface. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the alpha, the index, then the cosines
    MOYA_KERNEL static float compensation(const Albedos & albedos, float alpha, float eta, float outgoing, float incoming) {
        const float shape = Compensation::shape(albedos, alpha, outgoing, incoming);
        if (!(shape > 0.0F)) {
            return 0.0F;
        }
        return shape * bounced(albedos, eta, albedos.averageAt(alpha));
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
