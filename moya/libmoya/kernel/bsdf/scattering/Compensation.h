/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/scattering/Diffuse.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cmath>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * Kulla and Conty's energy compensation, as the lobes that reflect on either side share it. A
 * single scattering by GGX loses the light that meets more than one microfacet, and the
 * compensation gives it back as a lobe of its own, read from the albedo tables.
 *
 * - **The tables are read at one alpha**, the geometric mean of a lobe's two.
 * - **Its shape** is one minus each direction's albedo, over pi times one minus the mean albedo.
 *   A mean albedo of one loses nothing, and the shape is zero.
 * - **Its colour** is what the bounces between microfacets return, for the mean of the Fresnel
 *   factor or of the colour that each bounce reflects.
 * - **A sample** draws a visible normal with the chance of outgoing's albedo, and otherwise
 *   draws by the cosine, as the shape is.
 * - **A lobe works face up.** It turns two directions on the lower side to the upper before it
 *   reads them.
 **/
struct Compensation {
    /** The alpha the tables are read at for a lobe's two: their geometric mean. **/
    MOYA_KERNEL static float alphaOf(const glm::vec2 & alphas) {
        return std::sqrt(alphas.x * alphas.y);
    }

    /** The shape of what a reflection loses, for two cosines above the surface. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the alpha, then the two cosines
    MOYA_KERNEL static float shape(const Albedos & albedos, float alpha, float outgoing, float incoming) {
        const float mean = albedos.averageAt(alpha);
        if (!(mean < 1.0F)) {
            return 0.0F;
        }
        return (1.0F - albedos.at(outgoing, alpha)) * (1.0F - albedos.at(incoming, alpha)) * kInversePi / (1.0F - mean);
    }

    /**
     * The share of what a single scattering loses that the bounces between microfacets return,
     * for the mean a bounce reflects and the mean albedo. Light that leaves the first microfacet
     * meets more, each time by the reflected mean. Each bounce after the first escapes with the
     * mean albedo. The share is the reflected mean squared times the mean albedo, over one less
     * the reflected mean times one less the mean albedo.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the reflected mean, then the albedo
    MOYA_KERNEL static float bounced(float reflected, float mean) {
        return reflected * reflected * mean / (1.0F - (reflected * (1.0F - mean)));
    }

    /** The chance a sample draws a visible normal: outgoing's albedo, from zero to one. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the alpha, then the cosine
    MOYA_KERNEL static float share(const Albedos & albedos, float alpha, float outgoing) {
        return std::fmin(std::fmax(albedos.at(outgoing, alpha), 0.0F), 1.0F);
    }

    /** Turns two directions to put outgoing above the surface. Whether it lay below. **/
    MOYA_KERNEL static bool upward(glm::vec3 & outgoing, glm::vec3 & incoming) {
        if (outgoing.z < 0.0F) {
            outgoing.z = -outgoing.z;
            incoming.z = -incoming.z;
            return true;
        }
        return false;
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
