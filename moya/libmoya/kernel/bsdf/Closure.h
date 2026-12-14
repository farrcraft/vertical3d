/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/reflectance/Cauchy.h>
#include <moya/libmoya/kernel/bsdf/reflectance/F82.h>
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/reflectance/ThinFilm.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cmath>
#include <cstdint>

#include <glm/vec2.hpp>

namespace v3d::moya::kernel::bsdf {

/** How far from one a dielectric's index lies before it bends light at all. **/
inline constexpr float kLeastBend = 1.0e-3F;

/**
 * The GGX alpha a lobe spreads wider than for the guiding field to draw its directions. A
 * quadtree's cell is wider than a smoother lobe.
 **/
inline constexpr float kGuidedSpread = 0.05F;

/**
 * One lobe of a BSDF: its model, its weight at the path's wavelengths, the estimate of its albedo
 * that sampling picks it by, and what its model reads. A microfacet model reads its alphas along
 * the tangent and the bitangent, and a conductor its Fresnel factor. A dielectric reads a ratio of
 * indices of refraction: the side the shading normal points away from over the side it faces. It
 * reads too whether it is a thin slab with the same medium on both sides. A flipped dielectric
 * works in its frame turned over, so the ratio it reads is at least one. Its reflection is tinted
 * by its colour and its transmission by its transmitted colour. Its ratio is the one at the d
 * line, and its dispersion moves the ratio at each wavelength, a flipped one's by the inverse of
 * the factor. A specular reflection reads its
 * index and its colour. An Oren-Nayar lobe reads its colour as its reflectance, and its roughness,
 * and fuzz reads its colour and its roughness. A Burley lobe reads its colour as its reflectance,
 * and its roughness. A Schlick reflection reads its alphas, its colour, which tints it, and its
 * generalised Schlick factor. A hair reads the fibre its BSDF holds, and its
 * roughness is the root of its R lobe's longitudinal variance. A conductor's or a specular
 * reflection's Fresnel factor is mixed towards a thin film's by the film's weight. A coated
 * closure is the coat, which works in the coat's frame.
 *
 * A diffuse lobe that goes through scatters into the side of the surface opposite the one light
 * leaves towards, as the lobe mirrored through the surface: a diffuse transmission. A dielectric
 * that walks is a subsurface's, and a path it carries into the surface walks the medium the
 * subsurface gives. seen is the colour that walk is seen to reflect, which a denoiser's albedo
 * takes.
 *
 * label is the place of the closure's label among the render's labels, which a light path
 * expression reads at each event the closure makes, or kNoLabel for none.
 **/
struct Closure {
    Model model { Model::Diffuse };
    bool thin { false };
    spectrum::SampledSpectrum weight { 0.0F };
    float albedo { 0.0F };
    glm::vec2 alpha { 0.5F, 0.5F };
    reflectance::F82 fresnel;
    reflectance::GeneralSchlick schlick;
    float ior { 1.5F };
    reflectance::Cauchy dispersion;
    spectrum::SampledSpectrum colour { 1.0F };
    spectrum::SampledSpectrum transmitted { 1.0F };
    float roughness { 0.0F };
    reflectance::ThinFilm film;
    float filmWeight { 0.0F };
    bool coated { false };
    bool flipped { false };
    bool through { false };
    bool walks { false };
    spectrum::SampledSpectrum seen { 1.0F };
    std::uint32_t label { kNoLabel };

    /** Whether a thin film changes its Fresnel factor. **/
    MOYA_KERNEL bool filmed() const {
        return filmWeight > 0.0F && film.present();
    }

    /**
     * Whether it scatters into a single direction for each outgoing one, or two for a dielectric.
     * It does so as a mirror, as a microfacet lobe too smooth to have microfacets, or as a
     * dielectric whose index is so near one that light passes straight through. Such a closure
     * has no value and no density for any direction it is given, and only its sample finds its
     * light.
     **/
    MOYA_KERNEL bool singular() const {
        switch (model) {
            case Model::Mirror:
                return true;
            case Model::Conductor:
            case Model::Specular:
            case Model::Schlick:
                return scattering::Ggx::smooth(alpha);
            case Model::Dielectric:
                return scattering::Ggx::smooth(alpha) || !(ior > 1.0F + kLeastBend);
            case Model::Diffuse:
            case Model::OrenNayar:
            case Model::Fuzz:
            case Model::Hair:
            case Model::Burley:
                break;
        }
        return false;
    }

    /**
     * How rough a lobe it is, to widen a ray's cone by. It is its GGX alpha, or the geometric
     * mean of an anisotropic lobe's two. A hair's is its roughness, a diffuse lobe's one, and a
     * singular lobe's zero.
     **/
    MOYA_KERNEL float spread() const {
        if (singular()) {
            return 0.0F;
        }
        switch (model) {
            case Model::Conductor:
            case Model::Specular:
            case Model::Dielectric:
            case Model::Schlick:
                return std::sqrt(alpha.x * alpha.y);
            case Model::Mirror:
                return 0.0F;
            case Model::Hair:
                return roughness;
            case Model::Diffuse:
            case Model::OrenNayar:
            case Model::Fuzz:
            case Model::Burley:
                break;
        }
        return 1.0F;
    }

    /**
     * Whether it is a dielectric whose ratio of indices differs with the wavelength, so its
     * wavelengths leave by lobes of their own. A thin slab bends no light, and a walk's dielectric
     * takes the subsurface's single index, so neither disperses.
     **/
    MOYA_KERNEL bool dispersive() const {
        return model == Model::Dielectric && dispersion.present() && !thin && !walks;
    }

    /** A dielectric's ratio of indices at a wavelength in nanometres. **/
    MOYA_KERNEL float iorAt(float lambda) const {
        const float factor = dispersion.factor(lambda);
        return flipped ? ior / factor : ior * factor;
    }

    /**
     * Whether the guiding field may draw its directions: a lobe that is not singular, does not
     * disperse and does not walk, and spreads wider than a GGX alpha of kGuidedSpread. A diffuse
     * lobe's spread is one.
     **/
    MOYA_KERNEL bool guided() const {
        return !singular() && !dispersive() && !walks && spread() > kGuidedSpread;
    }

    /** Whether it is a diffuse, Oren-Nayar, Burley or fuzz lobe. **/
    MOYA_KERNEL bool diffuse() const {
        return model == Model::Diffuse || model == Model::OrenNayar || model == Model::Fuzz || model == Model::Burley;
    }

    /** The kind of bounce its sample makes: one that crosses the surface is a transmission. **/
    MOYA_KERNEL Lobe lobe(bool crossed) const {
        if (crossed) {
            return Lobe::Transmission;
        }
        if (singular()) {
            return Lobe::Specular;
        }
        return diffuse() ? Lobe::Diffuse : Lobe::Glossy;
    }
};

};  // namespace v3d::moya::kernel::bsdf
