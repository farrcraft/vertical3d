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
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/scattering/Mirror.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * The reflection of MaterialX's generalized_schlick_bsdf, in a frame whose z is the shading
 * normal and whose x is the tangent. It reflects on whichever side light leaves towards, as though
 * that side faced up.
 *
 * - **A single scattering** is GGX's, by the closure's alphas, times its generalised Schlick
 *   factor at the angle between outgoing and the microfacet normal.
 * - **What a single scattering loses** is given back as a conductor's is, coloured by the
 *   factor's mean over the bounces between microfacets. Both parts are reciprocal.
 * - **The closure's colour tints it**, both parts alike.
 * - **A sample** draws as a conductor's does.
 **/
struct Schlick {
    /** The value for two directions, before the closure's weight. **/
    MOYA_KERNEL static spectrum::SampledSpectrum evaluate(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming) {
        if (!(outgoing.z * incoming.z > 0.0F)) {
            return spectrum::SampledSpectrum(0.0F);
        }
        Compensation::upward(outgoing, incoming);
        const Ggx ggx { closure.alpha };
        const glm::vec3 normal = glm::normalize(outgoing + incoming);
        const spectrum::SampledSpectrum single = closure.schlick(glm::dot(outgoing, normal)) * ggx.reflected(outgoing, incoming);
        return closure.colour * (single + compensation(closure, shared.albedos, outgoing.z, incoming.z));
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
    MOYA_KERNEL static Singular scatter(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, float /*choice*/) {
        Singular out;
        out.direction = Mirror::sample(outgoing);
        out.value = closure.colour * closure.schlick(std::fabs(outgoing.z));
        return out;
    }

    /** The kind of bounce between two directions. **/
    MOYA_KERNEL static Lobe lobe(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return closure.lobe(outgoing.z * incoming.z < 0.0F);
    }

    /** What it reflects at each wavelength: its colour times its factor's mean. **/
    MOYA_KERNEL static spectrum::SampledSpectrum reflects(const Closure & closure, const Shared & /*shared*/) {
        return closure.colour * closure.schlick.average();
    }

    /**
     * Its albedo before its colour, at outgoing's cosine, for an alpha: the table's albedo times
     * the factor at the cosine, and what the compensation gives back. A layer below it is scaled
     * by one less this.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cosine, then the alpha
    MOYA_KERNEL static spectrum::SampledSpectrum albedo(const Albedos & albedos, float cosine, float alpha, const reflectance::GeneralSchlick & fresnel) {
        const float once = albedos.at(cosine, alpha);
        const float mean = albedos.averageAt(alpha);
        const spectrum::SampledSpectrum at = fresnel(cosine);
        const spectrum::SampledSpectrum average = fresnel.average();
        spectrum::SampledSpectrum out;
        for (int i = 0; i < spectrum::kSamples; ++i) {
            out[i] = (at[i] * once) + (mean < 1.0F ? (1.0F - once) * Compensation::bounced(average[i], mean) : 0.0F);
        }
        return out;
    }

 private:
    /** The compensation's value for two cosines above the surface. **/
    MOYA_KERNEL static spectrum::SampledSpectrum compensation(const Closure & closure, const Albedos & albedos, float outgoing, float incoming) {
        const float alpha = Compensation::alphaOf(closure.alpha);
        const float shape = Compensation::shape(albedos, alpha, outgoing, incoming);
        if (!(shape > 0.0F)) {
            return spectrum::SampledSpectrum(0.0F);
        }
        const float mean = albedos.averageAt(alpha);
        const spectrum::SampledSpectrum fresnel = closure.schlick.average();
        spectrum::SampledSpectrum out;
        for (int i = 0; i < spectrum::kSamples; ++i) {
            out[i] = shape * Compensation::bounced(fresnel[i], mean);
        }
        return out;
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
