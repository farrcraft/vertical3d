/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Drawn.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Models.h>
#include <moya/libmoya/kernel/bsdf/scattering/Dielectric.h>
#include <moya/libmoya/kernel/bsdf/scattering/Fibre.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/Pick.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/volume/Enclosed.h>

#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/** The most closures a BSDF holds. **/
inline constexpr std::uint32_t kMostClosures = 8;

/**
 * How a shading point scatters light: a list of weighted closures, each one lobe. Directions are
 * in world space and point away from the surface: outgoing towards where the light goes, incoming
 * towards where it comes from. Each closure works in a frame around a normal, whose tangent a
 * microfacet lobe's anisotropy follows: a coated closure in the coat's frame, and every other in
 * the shading frame.
 *
 * - **Its value is the sum of its closures' values**, each times its weight.
 * - **Its projected value** is the sum of each closure's value times the cosine of incoming to its
 *   own frame's normal. That is what light arriving along incoming is multiplied by.
 * - **A sample picks one closure** by its estimated albedo and draws a direction from it. The
 *   first random number picks the closure and is then stretched over the closure's share, so it
 *   is drawn from again. A third number picks between a dielectric's reflection and transmission.
 *   The sample is weighed by that closure alone: its value, over its own density times its chance
 *   of being picked. Each closure's light is then its own, whichever closures share a direction.
 * - **The density of a direction** sums each closure's density times the chance it is picked.
 *   sample() spreads its directions by it.
 * - **One closure's part** for a pair of directions is its projected value and its density times
 *   its chance, which a light sample weighs closure by closure.
 * - **A singular closure** has no value and no density for any direction it is given. Its sample
 *   is specular, as Sample says.
 * - **The albedo tables** are what a microfacet lobe's energy compensation reads, and the
 *   wavelengths what a thin film's interference and a dispersive dielectric's index read.
 * - **A dispersive closure** draws its direction by the lobe of one wavelength, which leads, and
 *   gives each wavelength its own value. Its density is the mean of its wavelengths' densities
 *   weighed by the path's chances, which is the density it draws with over which wavelength
 *   leads. A wavelength of no chance has ended, and gives no value and no density.
 * - **A guided closure** draws its direction from the guiding field with a chance of
 *   guide::kFieldShare, and from its own lobe otherwise. The first random number, stretched over
 *   the closure's share, chooses between them and is stretched again over its choice. Its
 *   density, for any direction, is the mixture of the field's density and its own, by those
 *   chances. Its value is its own, whichever drew the direction. The BSDF is guided while it
 *   holds a field, and a closure as Closure::guided() says.
 *
 * A diffuse lobe that goes through is evaluated, given a density and sampled as the lobe it
 * mirrors, with incoming mirrored through the surface.
 *
 * A hair closure scatters by the fibre the BSDF holds, in the shading frame, whose tangent runs
 * along a curve. Its sample's kind of bounce is the kind its model draws, and its part's the kind
 * of the lobe that carries most of the light between the two directions.
 *
 * The geometric surface and a closure's frame have to agree on whether two directions lie on one
 * side or cross the surface. Where they disagree, the closure gives the pair no value, no density
 * and no sample, so a reflection never crosses the geometric surface and a transmission always
 * does.
 **/
struct Bsdf {
    Closure closures[kMostClosures];
    std::uint32_t count { 0 };
    surface::Frame frame;
    surface::Frame coatFrame;
    glm::vec3 geometric { 0.0F, 0.0F, 1.0F };

    /** The index of refraction of the medium on the side the shading normal faces. **/
    float outside { 1.0F };
    Albedos albedos;
    spectrum::SampledWavelengths wavelengths;

    /**
     * The chances of the path's wavelengths, as a medium's tracking keeps them, with an average
     * of one. A dispersive closure weighs its wavelengths' densities by them.
     **/
    spectrum::SampledSpectrum chances { 1.0F };

    /**
     * The field that guides the point's directions, and the leaf of space the point is in. The
     * field is null where the point is not guided.
     **/
    const guide::Field * field { nullptr };
    std::uint32_t leaf { 0 };

    /** The fibre a hair closure scatters by. A BSDF holds one. **/
    scattering::Fibre fibre;

    /**
     * The weight of the holdouts at the point, which scatter nothing. Its mean, held to [0, 1], is
     * the share of the point a path cuts from the pixel.
     **/
    spectrum::SampledSpectrum holdout;

    /**
     * The share of each wavelength a blended material lets straight on through the point, which
     * scatters nothing. It is zero for any other material.
     **/
    spectrum::SampledSpectrum passes;

    /**
     * The radiance the point emits, which scatters nothing: the sum of its emission closures, and
     * the emission of a material that is shaded for it.
     **/
    spectrum::SampledSpectrum emission;

    /**
     * The medium the surface encloses at the point, of a material whose medium is shaded, which a
     * path takes as it crosses into the surface there.
     **/
    volume::Enclosed enclosed;

    /** Adds a closure of a model and a weight, as add() adds any closure. **/
    MOYA_KERNEL void add(Model model, const spectrum::SampledSpectrum & weight) {
        Closure closure;
        closure.model = model;
        closure.weight = weight;
        add(closure);
    }

    /**
     * Adds a closure, estimating its albedo as the mean of its weight over the wavelengths, times
     * the mean of what its model reflects. A hair's model reads its fibre, so the fibre is set
     * before it is added. A dielectric whose ratio of indices is below one is turned over. A
     * closure of no albedo is left out. A BSDF that holds kMostClosures replaces the one of the
     * smallest albedo with it, while that is smaller. The albedo tables are set before a specular
     * reflection is added.
     **/
    MOYA_KERNEL void add(Closure closure) {
        closure.albedo = closure.weight.average() * reflects(closure).average();
        if (closure.model == Model::Dielectric) {
            scattering::Dielectric::upright(closure);
        }
        if (!(closure.albedo > 0.0F)) {
            return;
        }
        std::uint32_t place = count;
        if (count >= kMostClosures) {
            place = 0;
            for (std::uint32_t i = 1; i < kMostClosures; ++i) {
                if (closures[i].albedo < closures[place].albedo) {
                    place = i;
                }
            }
            if (!(closures[place].albedo < closure.albedo)) {
                return;
            }
        } else {
            ++count;
        }
        closures[place] = closure;
    }

    /**
     * Lets a share of the light straight on through the point, in place of every thin dielectric
     * closure, whose reflection goes with it.
     **/
    MOYA_KERNEL void pass(const spectrum::SampledSpectrum & share) {
        passes = share;
        std::uint32_t kept = 0;
        for (std::uint32_t i = 0; i < count && i < kMostClosures; ++i) {
            if (closures[i].model == Model::Dielectric && closures[i].thin) {
                continue;
            }
            if (kept != i) {
                closures[kept] = closures[i];
            }
            ++kept;
        }
        count = kept;
    }

    /**
     * The frame a closure works in: the coat's for the coat, and the shading frame otherwise. A
     * flipped closure's is turned over, its normal and its bitangent reversed.
     **/
    MOYA_KERNEL surface::Frame frameOf(const Closure & closure) const {
        surface::Frame out = closure.coated ? coatFrame : frame;
        if (closure.flipped) {
            out.bitangent = -out.bitangent;
            out.normal = -out.normal;
        }
        return out;
    }

    /** The value for light coming in along incoming and leaving along outgoing. **/
    MOYA_KERNEL spectrum::SampledSpectrum evaluate(const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        return summed(outgoing, incoming, false);
    }

    /** The value with each closure's times its cosine of incoming to its frame's normal. **/
    MOYA_KERNEL spectrum::SampledSpectrum projected(const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        return summed(outgoing, incoming, true);
    }

    /** The density sample() draws incoming with, for outgoing. **/
    MOYA_KERNEL float density(const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        const float total = albedo();
        if (!(total > 0.0F)) {
            return 0.0F;
        }
        const Directions shaded = directionsIn(frame, outgoing, incoming);
        const Directions coated = directionsIn(coatFrame, outgoing, incoming);
        const float fielded = field != nullptr ? field->density(leaf, incoming) : 0.0F;
        float out = 0.0F;
        for (std::uint32_t i = 0; i < count && i < kMostClosures; ++i) {
            const Closure & closure = closures[i];
            const Directions local = turned(closure, closure.coated ? coated : shaded);
            if (closure.singular() || !local.agree) {
                continue;
            }
            out += (closure.albedo / total) * guidedDensity(closure, fielded, densityOf(closure, local.outgoing, local.incoming));
        }
        return out;
    }

    /**
     * A direction light comes in from for outgoing, drawn from two random numbers and a third. Its
     * value, projected value and density are the closure's that drew it.
     **/
    MOYA_KERNEL Sample sample(const glm::vec3 & outgoing, const glm::vec2 & u, float choice) const {
        Sample out;
        const float total = albedo();
        if (!(total > 0.0F)) {
            return out;
        }
        float shares[kMostClosures] {};
        const std::uint32_t held = count < kMostClosures ? count : kMostClosures;
        for (std::uint32_t i = 0; i < held; ++i) {
            shares[i] = closures[i].albedo / total;
        }
        const sample::Pick picked = sample::Pick::of(shares, held, u.x);
        if (picked.index >= held) {
            return out;
        }
        const float chance = picked.chance;
        const Closure & closure = closures[picked.index];
        out.closure = picked.index;
        out.label = closure.label;
        const surface::Frame own = frameOf(closure);
        const glm::vec3 local = own.toLocal(outgoing);
        if (closure.singular()) {
            const Singular scattered = singular(closure, local, choice);
            out.incoming = own.toWorld(scattered.direction);
            out.specular = true;
            out.lobe = closure.lobe(scattered.direction.z * local.z < 0.0F);
            if (scattered.chance > 0.0F && agrees(outgoing, out.incoming, local, scattered.direction)) {
                out.value = closure.weight * scattered.value;
                out.projected = out.value;
                out.density = chance * scattered.chance;
                if (scattered.dispersed) {
                    out.densities = scattered.chances * chance;
                    out.density = (chances * out.densities).average();
                    out.dispersed = true;
                }
            }
            return out;
        }
        const glm::vec2 stretched { picked.stretched, u.y };
        if (field != nullptr && closure.guided()) {
            drawGuided(out, closure, chance, outgoing, local, stretched, choice);
            return out;
        }
        const Drawn drawn = drawnBy(closure, local, stretched, choice);
        if (drawn.direction.x == 0.0F && drawn.direction.y == 0.0F && drawn.direction.z == 0.0F) {
            return out;
        }
        const glm::vec3 across = acrossOf(closure, drawn.direction);
        out.incoming = own.toWorld(across);
        out.lobe = closure.through ? closure.lobe(across.z * local.z < 0.0F) : drawn.lobe;
        out.roughness = closure.spread();
        out.diffuse = closure.diffuse();
        if (agrees(outgoing, out.incoming, local, across)) {
            out.value = closure.weight * valueOf(closure, local, across);
            out.projected = out.value * std::fabs(across.z);
            if (closure.dispersive()) {
                out.densities = scattering::Dielectric::densities(closure, shared(), local, across) * chance;
                out.density = (chances * out.densities).average();
                out.dispersed = true;
            } else {
                out.density = chance * densityOf(closure, local, across);
            }
        }
        return out;
    }

    /**
     * One closure's part for light coming in along incoming and leaving along outgoing: its
     * projected value, its density times its chance of being picked, the kind of bounce it makes,
     * and its label. A singular closure's part, and a part where the closure's frame and the
     * geometric surface disagree, has no value and no density.
     **/
    struct Part {
        spectrum::SampledSpectrum projected { 0.0F };
        float density { 0.0F };
        Lobe lobe { Lobe::Diffuse };
        bool diffuse { false };
        std::uint32_t label { kNoLabel };
    };

    /** The part of the closure at a place, for two directions in world space. **/
    MOYA_KERNEL Part part(std::uint32_t place, const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        Part out;
        const Closure & closure = closures[place];
        const Directions local = directionsIn(frameOf(closure), outgoing, incoming);
        out.lobe = lobeOf(closure, local.outgoing, local.incoming);
        out.diffuse = closure.diffuse();
        out.label = closure.label;
        const float total = albedo();
        if (closure.singular() || !local.agree || !(total > 0.0F)) {
            return out;
        }
        out.projected = closure.weight * valueOf(closure, local.outgoing, local.incoming) * std::fabs(local.incoming.z);
        const float fielded = field != nullptr && closure.guided() ? field->density(leaf, incoming) : 0.0F;
        out.density = (closure.albedo / total) * guidedDensity(closure, fielded, densityOf(closure, local.outgoing, local.incoming));
        return out;
    }

    /** Whether the BSDF is a hair's, whose one closure is the hair model. **/
    MOYA_KERNEL bool haired() const {
        return count != 0U && closures[0].model == Model::Hair;
    }

    /** The sum of the closures' estimated albedos. **/
    MOYA_KERNEL float albedo() const {
        float out = 0.0F;
        for (std::uint32_t i = 0; i < count && i < kMostClosures; ++i) {
            out += closures[i].albedo;
        }
        return out;
    }

    /**
     * The share of the closures' estimated albedos that its singular closures hold, or zero. A
     * dielectric that walks is not counted singular, since the walk below it spreads its light.
     **/
    MOYA_KERNEL float singularShare() const {
        float all = 0.0F;
        float singular = 0.0F;
        for (std::uint32_t i = 0; i < count && i < kMostClosures; ++i) {
            all += closures[i].albedo;
            singular += closures[i].singular() && !closures[i].walks ? closures[i].albedo : 0.0F;
        }
        return all > 0.0F ? singular / all : 0.0F;
    }

    /**
     * The albedo of its closures that are not singular, at each wavelength: each one's weight
     * times what its model reflects, as add() estimates them but at each wavelength apart. A
     * dielectric that walks gives its weight times the colour its walk is seen to reflect.
     **/
    MOYA_KERNEL spectrum::SampledSpectrum spreadAlbedo() const {
        spectrum::SampledSpectrum out(0.0F);
        for (std::uint32_t i = 0; i < count && i < kMostClosures; ++i) {
            if (closures[i].walks) {
                out += closures[i].weight * closures[i].seen;
            } else if (!closures[i].singular()) {
                out += closures[i].weight * reflects(closures[i]);
            }
        }
        return out;
    }

    /**
     * What the singular closure at a place transmits for outgoing, in world space. It gives the
     * direction it sends light through the surface along, and what it carries there with its weight
     * and no cosine. It gives too the chance its sample takes that direction. A closure that
     * reflects alone for outgoing, such as a dielectric past its critical angle, gives a chance of
     * zero.
     **/
    MOYA_KERNEL Singular transmits(std::uint32_t place, const glm::vec3 & outgoing) const {
        // the third number just below one, which picks the transmission wherever there is one
        constexpr float kLast = 1.0F - (1.0F / 16777216.0F);
        const Closure & closure = closures[place];
        const surface::Frame own = frameOf(closure);
        const glm::vec3 local = own.toLocal(outgoing);
        Singular out = singular(closure, local, kLast);
        if (!(out.direction.z * local.z < 0.0F)) {
            out.chance = 0.0F;
        }
        out.direction = own.toWorld(out.direction);
        out.value = closure.weight * out.value;
        return out;
    }

    /**
     * What a sample drawn from the closure at a place alone carries for two directions in world
     * space. That is its projected value, with its weight, over its own density. The density takes
     * no chance of picking the closure, and no guiding. Zero where it has no density for them.
     **/
    MOYA_KERNEL spectrum::SampledSpectrum carriedBy(std::uint32_t place, const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        const Closure & closure = closures[place];
        const Directions local = directionsIn(frameOf(closure), outgoing, incoming);
        const float density = local.agree ? densityOf(closure, local.outgoing, local.incoming) : 0.0F;
        if (closure.singular() || !(density > 0.0F)) {
            return spectrum::SampledSpectrum(0.0F);
        }
        return closure.weight * valueOf(closure, local.outgoing, local.incoming) * (std::fabs(local.incoming.z) / density);
    }

 private:
    /**
     * A closure's density for a direction: its own, or for a closure the field guides, the
     * mixture of the field's density and its own.
     **/
    MOYA_KERNEL float guidedDensity(const Closure & closure, float fielded, float own) const {
        if (field == nullptr || !closure.guided()) {
            return own;
        }
        return (guide::kFieldShare * fielded) + ((1.0F - guide::kFieldShare) * own);
    }

    /**
     * Fills a guided closure's sample, picked with a chance: a direction from the field or from
     * the closure's lobe, as the first number chooses, and the closure's value along it. A
     * direction the field draws that the closure sends no light along is no sample, and one it
     * sends light along takes the kind of bounce the closure makes between the two directions.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - world space, then the frame
    MOYA_KERNEL void drawGuided(Sample & out, const Closure & closure, float chance, const glm::vec3 & outgoing, const glm::vec3 & local, glm::vec2 u,
        float choice) const {
        const surface::Frame own = frameOf(closure);
        const bool fielded = u.x < guide::kFieldShare;
        u.x = fielded ? sample::Pick::stretch(u.x, 0.0F, guide::kFieldShare) : sample::Pick::stretch(u.x, guide::kFieldShare, 1.0F - guide::kFieldShare);
        glm::vec3 across { 0.0F };
        float fieldDensity = 0.0F;
        if (fielded) {
            out.incoming = field->sample(leaf, u, fieldDensity);
            across = own.toLocal(out.incoming);
            out.lobe = lobeOf(closure, local, across);
        } else {
            const Drawn drawn = drawnBy(closure, local, u, choice);
            if (drawn.direction.x == 0.0F && drawn.direction.y == 0.0F && drawn.direction.z == 0.0F) {
                return;
            }
            across = acrossOf(closure, drawn.direction);
            out.incoming = own.toWorld(across);
            out.lobe = closure.through ? closure.lobe(across.z * local.z < 0.0F) : drawn.lobe;
            fieldDensity = field->density(leaf, out.incoming);
        }
        out.roughness = closure.spread();
        out.diffuse = closure.diffuse();
        if (!agrees(outgoing, out.incoming, local, across)) {
            return;
        }
        out.value = closure.weight * valueOf(closure, local, across);
        if (fielded && out.value.black()) {
            return;
        }
        out.projected = out.value * std::fabs(across.z);
        out.density = chance * guidedDensity(closure, fieldDensity, densityOf(closure, local, across));
    }

    /** What the BSDF shares with each closure's model. **/
    MOYA_KERNEL scattering::Shared shared() const {
        return scattering::Shared { albedos, wavelengths, chances, fibre };
    }

    /** What a closure's model reflects at each wavelength, which add() estimates its albedo by. **/
    MOYA_KERNEL spectrum::SampledSpectrum reflects(const Closure & closure) const {
        return modelled(closure.model, [this, &closure](auto model) { return decltype(model)::reflects(closure, shared()); });
    }

    /** Two directions in a frame, and whether it and the geometric surface agree on them. **/
    struct Directions {
        glm::vec3 outgoing { 0.0F };
        glm::vec3 incoming { 0.0F };
        bool agree { false };
    };

    /** A direction in a closure's frame, mirrored through the surface when it goes through. **/
    MOYA_KERNEL static glm::vec3 acrossOf(const Closure & closure, const glm::vec3 & direction) {
        return closure.through ? glm::vec3 { direction.x, direction.y, -direction.z } : direction;
    }

    /** Two directions in a closure's frame, from the same two in the frame it turns over. **/
    MOYA_KERNEL static Directions turned(const Closure & closure, const Directions & unturned) {
        if (!closure.flipped) {
            return unturned;
        }
        Directions out = unturned;
        out.outgoing = glm::vec3 { unturned.outgoing.x, -unturned.outgoing.y, -unturned.outgoing.z };
        out.incoming = glm::vec3 { unturned.incoming.x, -unturned.incoming.y, -unturned.incoming.z };
        return out;
    }

    /** Two directions in world space, in a frame. **/
    MOYA_KERNEL Directions directionsIn(const surface::Frame & within, const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        Directions out;
        out.outgoing = within.toLocal(outgoing);
        out.incoming = within.toLocal(incoming);
        out.agree = agrees(outgoing, incoming, out.outgoing, out.incoming);
        return out;
    }

    /**
     * Whether the geometric surface and a frame agree that two directions lie on one side, or that
     * they lie on either side. The directions are given in world space and in the frame.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - two in world space, two in the frame
    MOYA_KERNEL bool agrees(const glm::vec3 & outgoing, const glm::vec3 & incoming, const glm::vec3 & local, const glm::vec3 & towards) const {
        const float across = glm::dot(outgoing, geometric) * glm::dot(incoming, geometric);
        const float shaded = local.z * towards.z;
        return (across > 0.0F && shaded > 0.0F) || (across < 0.0F && shaded < 0.0F);
    }

    /** Where a singular closure scatters outgoing, in its frame, by the third number. **/
    MOYA_KERNEL Singular singular(const Closure & closure, const glm::vec3 & outgoing, float choice) const {
        return modelled(closure.model, [this, &closure, &outgoing, choice](auto model) {
            using M = decltype(model);
            if constexpr (Scatters<M>) {
                return M::scatter(closure, shared(), outgoing, choice);
            } else {
                return Singular {};
            }
        });
    }

    /**
     * The sum of the closures' values for two directions in world space, each closure's taken in
     * its own frame, and times its cosine of incoming where projecting.
     **/
    MOYA_KERNEL spectrum::SampledSpectrum summed(const glm::vec3 & outgoing, const glm::vec3 & incoming, bool projecting) const {
        const Directions shaded = directionsIn(frame, outgoing, incoming);
        const Directions coated = directionsIn(coatFrame, outgoing, incoming);
        spectrum::SampledSpectrum out(0.0F);
        for (std::uint32_t i = 0; i < count && i < kMostClosures; ++i) {
            const Closure & closure = closures[i];
            const Directions local = turned(closure, closure.coated ? coated : shaded);
            if (closure.singular() || !local.agree) {
                continue;
            }
            const float cosine = projecting ? std::fabs(local.incoming.z) : 1.0F;
            out += closure.weight * valueOf(closure, local.outgoing, local.incoming) * cosine;
        }
        return out;
    }

    /** One closure's value, without its weight, for two directions in its frame. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - outgoing, then incoming
    MOYA_KERNEL spectrum::SampledSpectrum valueOf(const Closure & closure, const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        const glm::vec3 across = acrossOf(closure, incoming);
        return modelled(closure.model, [this, &closure, &outgoing, &across](auto model) {
            using M = decltype(model);
            if constexpr (Spreads<M>) {
                return M::evaluate(closure, shared(), outgoing, across);
            } else {
                return spectrum::SampledSpectrum(0.0F);
            }
        });
    }

    /** One closure's density, for two directions in its frame. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - outgoing, then incoming
    MOYA_KERNEL float densityOf(const Closure & closure, const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        const glm::vec3 across = acrossOf(closure, incoming);
        return modelled(closure.model, [this, &closure, &outgoing, &across](auto model) {
            using M = decltype(model);
            if constexpr (Spreads<M>) {
                return M::density(closure, shared(), outgoing, across);
            } else {
                return 0.0F;
            }
        });
    }

    /** A direction a closure's model draws for outgoing, in its frame, before it goes through. **/
    MOYA_KERNEL Drawn drawnBy(const Closure & closure, const glm::vec3 & outgoing, const glm::vec2 & u, float choice) const {
        return modelled(closure.model, [this, &closure, &outgoing, &u, choice](auto model) {
            using M = decltype(model);
            if constexpr (Spreads<M>) {
                return M::sample(closure, shared(), outgoing, u, choice);
            } else {
                return Drawn {};
            }
        });
    }

    /** The kind of bounce a closure makes between two directions in its frame. **/
    MOYA_KERNEL Lobe lobeOf(const Closure & closure, const glm::vec3 & outgoing, const glm::vec3 & incoming) const {
        return modelled(closure.model, [this, &closure, &outgoing, &incoming](auto model) {
            using M = decltype(model);
            if constexpr (Spreads<M>) {
                return M::lobe(closure, shared(), outgoing, incoming);
            } else {
                return closure.lobe(outgoing.z * incoming.z < 0.0F);
            }
        });
    }
};

};  // namespace v3d::moya::kernel::bsdf
