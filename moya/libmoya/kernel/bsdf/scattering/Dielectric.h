/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Drawn.h>
#include <moya/libmoya/kernel/bsdf/scattering/Compensation.h>
#include <moya/libmoya/kernel/bsdf/scattering/Diffuse.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Fresnel.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/Pick.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/** The least share of energy a single scattering loses on each side before it is given back. **/
inline constexpr float kLeastLoss = 1.0e-5F;

/**
 * The interface between two dielectrics, in a frame whose z is the shading normal and whose x is
 * the tangent. The shading normal points outside, and the closure's index is inside's over
 * outside's, at least one. An index of one lets light straight through. It reflects light on the
 * side it leaves towards and transmits it to the other side.
 *
 * - **A single scattering** is GGX's, by the closure's alphas. Each microfacet reflects by
 *   Fresnel's equations at the angle between outgoing and its normal, and refracts the rest.
 * - **The closure's colour tints its reflection**, and its transmitted colour its transmission.
 * - **A transmission's value is the radiance it carries**, divided by the square of the ratio of
 *   the indices, eta, the index of incoming's side over outgoing's. Its value over the square of
 *   the index on outgoing's side is reciprocal.
 * - **What a single scattering loses** is given back by Kulla and Conty's compensation. It is a
 *   lobe of one minus outgoing's albedo, times one minus incoming's albedo on incoming's side, over
 *   pi times one minus that side's mean albedo. A share of it is transmitted, which energy and
 *   reciprocity across the interface fix together: from outside, the share a smooth interface
 *   transmits, and from inside, whatever keeps the two reciprocal. When that would exceed one,
 *   inside's share is one and outside's follows from it.
 * - **A thin slab** has the same medium on both sides. It reflects as a GGX reflection by the
 *   slab's Fresnel factor, counting the light that bounces inside it, and transmits the rest along
 *   the reflection's mirror image through the surface. Its compensation is a reflection's, the
 *   slab's mean reflectance of it reflected and the rest transmitted.
 * - **A sample** draws a visible normal with the chance of outgoing's albedo, then reflects about
 *   it by its Fresnel factor or refracts through it. Otherwise it draws by the cosine on the side
 *   the compensation's share picks.
 *
 * The albedos are read at the geometric mean of the two alphas.
 *
 * **A dispersive one** reads its ratio at each wavelength. A sample is drawn by the ratio of the
 * wavelength that leads. That is the hero, or in an RGB build a channel picked by the third number
 * in proportion to the path's chances, which is then stretched over its share. Each
 * wavelength's value is its own, and the density is the mean of each wavelength's density
 * weighed by the path's chances. A smooth reflection leaves every wavelength along one direction,
 * so each wavelength's chance of it is its own Fresnel factor. A smooth refraction bends each
 * wavelength its own way, so only the leading one carries light along its direction, and the
 * others have no chance of it.
 **/
struct Dielectric {
    /** The value for two directions, before the closure's weight. **/
    MOYA_KERNEL static spectrum::SampledSpectrum evaluate(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming) {
        glm::vec3 up = outgoing;
        glm::vec3 towards = incoming;
        Compensation::upward(up, towards);
        if (!(up.z > 0.0F) || towards.z == 0.0F) {
            return spectrum::SampledSpectrum(0.0F);
        }
        const spectrum::SampledSpectrum & tint = towards.z < 0.0F ? closure.transmitted : closure.colour;
        if (!closure.dispersive()) {
            return tint * valueAt(closure, shared, outgoing, incoming, index(closure));
        }
        spectrum::SampledSpectrum out(0.0F);
        for (int i = 0; i < spectrum::kSamples; ++i) {
            if (shared.chances[i] > 0.0F) {
                out[i] = valueAt(closure, shared, outgoing, incoming, indexAt(closure, shared, i));
            }
        }
        return tint * out;
    }

    /**
     * The density sample() draws incoming with, for outgoing. A dispersive closure's is the mean
     * of its wavelengths' densities weighed by the path's chances.
     **/
    MOYA_KERNEL static float density(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming) {
        if (!closure.dispersive()) {
            return densityAt(closure, shared, outgoing, incoming, index(closure));
        }
        return (shared.chances * densities(closure, shared, outgoing, incoming)).average();
    }

    /**
     * The density at each wavelength that sample() would draw incoming with for outgoing, had that
     * wavelength led, and none at a wavelength of no chance.
     **/
    MOYA_KERNEL static spectrum::SampledSpectrum densities(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming) {
        spectrum::SampledSpectrum out(0.0F);
        for (int i = 0; i < spectrum::kSamples; ++i) {
            if (shared.chances[i] > 0.0F) {
                out[i] = densityAt(closure, shared, outgoing, incoming, indexAt(closure, shared, i));
            }
        }
        return out;
    }

    /**
     * A direction light comes in from, drawn from two random numbers and a third that picks a
     * side. A zero direction is no sample: a microfacet's reflection that falls below the surface,
     * or its refraction that comes out above it.
     **/
    MOYA_KERNEL static Drawn sample(const Closure & closure, const Shared & shared, const glm::vec3 & outgoing, const glm::vec2 & u, float choice) {
        const Albedos & albedos = shared.albedos;
        float ior = index(closure);
        if (closure.dispersive()) {
            const Led led = ledBy(closure, shared, choice);
            ior = led.ior;
            choice = led.choice;
        }
        const bool inside = outgoing.z < 0.0F;
        const float side = inside ? -1.0F : 1.0F;
        const glm::vec3 up { outgoing.x, outgoing.y, outgoing.z * side };
        const Ggx ggx { closure.alpha };
        float single = 0.0F;
        float crosses = 0.0F;
        float eta = ior;
        if (closure.thin) {
            single = Compensation::share(albedos, Compensation::alphaOf(closure.alpha), up.z);
            crosses = 1.0F - albedos.slabAt(ior);
        } else {
            const Lost lost = lostOf(closure, albedos, up.z, inside, ior);
            single = 1.0F - lost.own;
            crosses = lost.crosses;
            eta = inside ? 1.0F / ior : ior;
        }
        glm::vec3 out { 0.0F };
        if (u.x < single) {
            const glm::vec3 normal = ggx.sampleVisible(up, glm::vec2 { u.x / single, u.y });
            const float facing = glm::dot(up, normal);
            const float reflected = closure.thin ? reflectance::Fresnel::slab(facing, eta) : reflectance::Fresnel::reflected(facing, eta);
            out = (2.0F * facing * normal) - up;
            const bool crossed = !(choice < reflected);
            if (crossed && !closure.thin) {
                if (!reflectance::Fresnel::refract(up, normal, eta, out) || !(out.z < 0.0F)) {
                    return Drawn {};
                }
            } else if (!(out.z > 0.0F)) {
                return Drawn {};
            } else if (crossed) {
                out.z = -out.z;
            }
        } else {
            out = Diffuse::sample(up, glm::vec2 { (u.x - single) / (1.0F - single), u.y });
            if (!(choice < 1.0F - crosses)) {
                out.z = -out.z;
            }
        }
        return Drawn { glm::vec3 { out.x, out.y, out.z * side }, closure.lobe(out.z < 0.0F) };
    }

    /**
     * What a smooth dielectric scatters outgoing into: its mirror direction by its Fresnel factor,
     * or straight on through it, by the third random number. A thin slab passes light through
     * unbent, and an interface bends it by the ratio of the indices.
     **/
    MOYA_KERNEL static Singular scatter(const Closure & closure, const Shared & shared, const glm::vec3 & outgoing, float choice) {
        if (closure.dispersive()) {
            return dispersed(closure, shared, outgoing, choice);
        }
        const bool inside = outgoing.z < 0.0F;
        const float cosine = std::fabs(outgoing.z);
        const float eta = closure.thin || !inside ? index(closure) : 1.0F / index(closure);
        const float reflected = closure.thin ? reflectance::Fresnel::slab(cosine, eta) : reflectance::Fresnel::reflected(cosine, eta);
        Singular out;
        if (choice < reflected) {
            out.direction = glm::vec3 { -outgoing.x, -outgoing.y, outgoing.z };
            out.value = closure.colour * reflected;
            out.chance = reflected;
            return out;
        }
        const float transmitted = 1.0F - reflected;
        out.chance = transmitted;
        if (closure.thin) {
            out.direction = -outgoing;
            out.value = closure.transmitted * transmitted;
            return out;
        }
        const float side = inside ? -1.0F : 1.0F;
        glm::vec3 bent { 0.0F };
        reflectance::Fresnel::refract(glm::vec3 { outgoing.x, outgoing.y, cosine }, glm::vec3 { 0.0F, 0.0F, 1.0F }, eta, bent);
        out.direction = glm::vec3 { bent.x, bent.y, bent.z * side };
        out.value = closure.transmitted * (transmitted / (eta * eta));
        return out;
    }

    /** The kind of bounce between two directions. **/
    MOYA_KERNEL static Lobe lobe(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return closure.lobe(outgoing.z * incoming.z < 0.0F);
    }

    /**
     * What it scatters at each wavelength, by which a BSDF estimates its albedo: whichever of its
     * colour and its transmitted colour has the larger mean.
     **/
    MOYA_KERNEL static spectrum::SampledSpectrum reflects(const Closure & closure, const Shared & /*shared*/) {
        return closure.colour.average() >= closure.transmitted.average() ? closure.colour : closure.transmitted;
    }

    /** A closure whose ratio of indices is below one, turned over to read its inverse. **/
    MOYA_KERNEL static void upright(Closure & closure) {
        if (closure.ior > 0.0F && closure.ior < 1.0F) {
            closure.ior = 1.0F / closure.ior;
            closure.flipped = !closure.flipped;
        }
    }

 private:
    /**
     * What a single scattering loses at outgoing's cosine, and how the compensation gives it back:
     * the factors of its reflected and transmitted lobes, and the share of it transmitted.
     **/
    struct Lost {
        float own { 0.0F };
        float reflected { 0.0F };
        float crossed { 0.0F };
        float crosses { 0.0F };
    };

    /**
     * A refraction between two directions on either side. It holds the microfacet normal that
     * bends one into the other, facing outgoing, and each direction's cosine to it. The change of
     * variables between them divides by the square of their sum, the denominator. It is not found
     * when either direction faces the normal the wrong way.
     **/
    struct Refraction {
        glm::vec3 normal { 0.0F, 0.0F, 1.0F };
        float outgoing { 0.0F };
        float incoming { 0.0F };
        float denominator { 0.0F };
        bool found { false };
    };

    /** The wavelength that leads a dispersive sample, its ratio, and the number left. **/
    struct Led {
        int place { 0 };
        float ior { 1.0F };
        float choice { 0.0F };
    };

    /** The value for two directions at a ratio of indices, before the weight and the tint. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - outgoing, incoming, then the ratio
    MOYA_KERNEL static float valueAt(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming, float ior) {
        const Albedos & albedos = shared.albedos;
        const bool inside = Compensation::upward(outgoing, incoming);
        if (!(outgoing.z > 0.0F) || incoming.z == 0.0F) {
            return 0.0F;
        }
        const Ggx ggx { closure.alpha };
        const float alpha = Compensation::alphaOf(closure.alpha);
        if (closure.thin) {
            const bool crossed = incoming.z < 0.0F;
            const glm::vec3 mirrored { incoming.x, incoming.y, std::fabs(incoming.z) };
            const float reflected = reflectance::Fresnel::slab(glm::dot(outgoing, glm::normalize(outgoing + mirrored)), ior);
            const float share = crossed ? 1.0F - albedos.slabAt(ior) : albedos.slabAt(ior);
            return ((crossed ? 1.0F - reflected : reflected) * ggx.reflected(outgoing, mirrored)) +
                (share * Compensation::shape(albedos, alpha, outgoing.z, mirrored.z));
        }
        const float eta = inside ? 1.0F / ior : ior;
        const Lost lost = lostOf(closure, albedos, outgoing.z, inside, ior);
        if (incoming.z > 0.0F) {
            const glm::vec3 normal = glm::normalize(outgoing + incoming);
            const float compensation = lost.own * lost.reflected * (1.0F - albedos.dielectricAt(incoming.z, alpha, ior, inside));
            return (reflectance::Fresnel::reflected(glm::dot(outgoing, normal), eta) * ggx.reflected(outgoing, incoming)) + compensation;
        }
        const Refraction through = refraction(outgoing, incoming, eta);
        float single = 0.0F;
        if (through.found) {
            const float transmitted = 1.0F - reflectance::Fresnel::reflected(through.outgoing, eta);
            single = transmitted * ggx.distribution(through.normal) * ggx.shadowing(outgoing, incoming) * std::fabs(through.incoming) * through.outgoing /
                (outgoing.z * -incoming.z * through.denominator * through.denominator);
        }
        const float compensation = lost.own * lost.crossed * (1.0F - albedos.dielectricAt(-incoming.z, alpha, ior, !inside));
        return (single + compensation) / (eta * eta);
    }

    /** The density sample() draws incoming with, for outgoing, at a ratio of indices. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - outgoing, incoming, then the ratio
    MOYA_KERNEL static float densityAt(const Closure & closure, const Shared & shared, glm::vec3 outgoing, glm::vec3 incoming, float ior) {
        const Albedos & albedos = shared.albedos;
        const bool inside = Compensation::upward(outgoing, incoming);
        if (!(outgoing.z > 0.0F) || incoming.z == 0.0F) {
            return 0.0F;
        }
        const Ggx ggx { closure.alpha };
        const float cosine = std::fabs(incoming.z) * kInversePi;
        if (closure.thin) {
            const bool crossed = incoming.z < 0.0F;
            const glm::vec3 mirrored { incoming.x, incoming.y, std::fabs(incoming.z) };
            const float single = Compensation::share(albedos, Compensation::alphaOf(closure.alpha), outgoing.z);
            const float reflected = reflectance::Fresnel::slab(glm::dot(outgoing, glm::normalize(outgoing + mirrored)), ior);
            const float side = crossed ? 1.0F - albedos.slabAt(ior) : albedos.slabAt(ior);
            return (single * (crossed ? 1.0F - reflected : reflected) * ggx.reflectedDensity(outgoing, mirrored)) + ((1.0F - single) * side * cosine);
        }
        const float eta = inside ? 1.0F / ior : ior;
        const Lost lost = lostOf(closure, albedos, outgoing.z, inside, ior);
        const float single = 1.0F - lost.own;
        if (incoming.z > 0.0F) {
            const glm::vec3 normal = glm::normalize(outgoing + incoming);
            const float reflected = reflectance::Fresnel::reflected(glm::dot(outgoing, normal), eta);
            return (single * reflected * ggx.reflectedDensity(outgoing, incoming)) + (lost.own * (1.0F - lost.crosses) * cosine);
        }
        const Refraction through = refraction(outgoing, incoming, eta);
        float drawn = 0.0F;
        if (through.found) {
            const float transmitted = 1.0F - reflectance::Fresnel::reflected(through.outgoing, eta);
            drawn = single * transmitted * ggx.visible(outgoing, through.normal) * std::fabs(through.incoming) / (through.denominator * through.denominator);
        }
        return drawn + (lost.own * lost.crosses * cosine);
    }

    /** The closure's index of refraction, no less than one. **/
    MOYA_KERNEL static float index(const Closure & closure) {
        return std::fmax(closure.ior, 1.0F);
    }

    /** A dispersive closure's index at a place of the wavelengths, no less than one. **/
    MOYA_KERNEL static float indexAt(const Closure & closure, const Shared & shared, int place) {
        return std::fmax(closure.iorAt(shared.wavelengths.at(place)), 1.0F);
    }

    /**
     * The wavelength that leads a dispersive closure's sample: the hero, or in an RGB build a
     * channel picked by a number in proportion to the path's chances, the number then stretched
     * over its share.
     **/
    MOYA_KERNEL static Led ledBy(const Closure & closure, const Shared & shared, float choice) {
        Led out { .place = 0, .ior = 1.0F, .choice = choice };
#ifdef MOYA_RGB
        float shares[spectrum::kSamples] {};
        const float total = shared.chances.average() * static_cast<float>(spectrum::kSamples);
        for (int i = 0; total > 0.0F && i < spectrum::kSamples; ++i) {
            shares[i] = shared.chances[i] / total;
        }
        const sample::Pick picked = sample::Pick::of(shares, static_cast<std::uint32_t>(spectrum::kSamples), choice);
        if (picked.index < static_cast<std::uint32_t>(spectrum::kSamples)) {
            out.place = static_cast<int>(picked.index);
            out.choice = picked.stretched;
        }
#endif
        out.ior = indexAt(closure, shared, out.place);
        return out;
    }

    /**
     * What a smooth dispersive dielectric scatters outgoing into, led by one wavelength: its
     * mirror direction by the leading wavelength's Fresnel factor, each wavelength carrying its
     * own, or that wavelength's refraction, which it alone carries.
     **/
    MOYA_KERNEL static Singular dispersed(const Closure & closure, const Shared & shared, const glm::vec3 & outgoing, float choice) {
        const Led led = ledBy(closure, shared, choice);
        const bool inside = outgoing.z < 0.0F;
        const float cosine = std::fabs(outgoing.z);
        const float eta = inside ? 1.0F / led.ior : led.ior;
        const float reflected = reflectance::Fresnel::reflected(cosine, eta);
        Singular out;
        out.dispersed = true;
        out.chances = spectrum::SampledSpectrum(0.0F);
        out.value = spectrum::SampledSpectrum(0.0F);
        if (led.choice < reflected) {
            out.direction = glm::vec3 { -outgoing.x, -outgoing.y, outgoing.z };
            for (int i = 0; i < spectrum::kSamples; ++i) {
                if (shared.chances[i] > 0.0F) {
                    const float own = indexAt(closure, shared, i);
                    out.chances[i] = reflectance::Fresnel::reflected(cosine, inside ? 1.0F / own : own);
                }
            }
            out.value = closure.colour * out.chances;
            out.chance = reflected;
            return out;
        }
        const float transmitted = 1.0F - reflected;
        const float side = inside ? -1.0F : 1.0F;
        glm::vec3 bent { 0.0F };
        reflectance::Fresnel::refract(glm::vec3 { outgoing.x, outgoing.y, cosine }, glm::vec3 { 0.0F, 0.0F, 1.0F }, eta, bent);
        out.direction = glm::vec3 { bent.x, bent.y, bent.z * side };
        out.chance = transmitted;
        out.chances[led.place] = transmitted;
        out.value[led.place] = closure.transmitted[led.place] * (transmitted / (eta * eta));
        return out;
    }

    /** The refraction between outgoing, above the surface, and incoming, below it. **/
    MOYA_KERNEL static Refraction refraction(const glm::vec3 & outgoing, const glm::vec3 & incoming, float eta) {
        Refraction out;
        const glm::vec3 sum = outgoing + (eta * incoming);
        if (!(glm::dot(sum, sum) > 0.0F)) {
            return out;
        }
        out.normal = glm::normalize(sum);
        if (out.normal.z < 0.0F) {
            out.normal = -out.normal;
        }
        out.outgoing = glm::dot(outgoing, out.normal);
        out.incoming = glm::dot(incoming, out.normal);
        out.denominator = out.incoming + (out.outgoing / eta);
        out.found = out.outgoing > 0.0F && out.incoming < 0.0F && out.denominator != 0.0F;
        return out;
    }

    /** What a single scattering loses at a cosine on a side and a ratio, and how it returns. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cosine, then the side
    MOYA_KERNEL static Lost lostOf(const Closure & closure, const Albedos & albedos, float cosine, bool inside, float ior) {
        const float alpha = Compensation::alphaOf(closure.alpha);
        const float eta = ior;
        const float outside = 1.0F - albedos.dielectricAverageAt(alpha, eta, false);
        const float within = 1.0F - albedos.dielectricAverageAt(alpha, eta, true);
        Lost out;
        if (!(outside > kLeastLoss) || !(within > kLeastLoss)) {
            return out;
        }
        const float squared = eta * eta;
        float fromOutside = albedos.transmittedAt(eta);
        float fromInside = fromOutside * outside / (squared * within);
        if (fromInside > 1.0F) {
            fromInside = 1.0F;
            fromOutside = squared * within / outside;
        }
        out.crosses = inside ? fromInside : fromOutside;
        out.own = std::fmin(std::fmax(1.0F - albedos.dielectricAt(cosine, alpha, eta, inside), 0.0F), 1.0F);
        out.reflected = (1.0F - out.crosses) * kInversePi / (inside ? within : outside);
        out.crossed = out.crosses * kInversePi / (inside ? outside : within);
        return out;
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
