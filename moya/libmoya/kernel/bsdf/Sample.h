/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/**
 * A direction a BSDF sampled from one of its closures, closure, by its place in the BSDF: the
 * direction light comes in from, in world space, and the kind of bounce. Its value and projected
 * value are that closure's alone for the direction, and its density is the closure's own density
 * times its chance of being picked. A density of zero is no sample.
 *
 * A specular sample was drawn from a closure that scatters into a single direction. Its value and
 * its projected value are the share of light that closure carries along incoming, with no cosine,
 * and its density is the chance the closure was picked. No other strategy can draw its
 * direction, so nothing weighs it against one.
 *
 * Its roughness is that of the closure it was drawn from, which widens a ray's cone. It is a
 * microfacet lobe's GGX alpha, or the geometric mean of an anisotropic lobe's two, a hair's
 * roughness, one for a diffuse lobe, and zero for a specular sample. diffuse is whether that
 * closure is a diffuse, Oren-Nayar or fuzz lobe, whichever side of the surface the sample leaves
 * on, and label is that closure's label.
 *
 * A dispersed sample was drawn from a dispersive closure, whose density differs with the
 * wavelength that leads the draw. densities holds each wavelength's density for the direction,
 * times the closure's chance of being picked, and density is their mean weighed by the path's
 * chances. The path's chances are rescaled by them, as a medium's tracking rescales them.
 **/
struct Sample {
    glm::vec3 incoming { 0.0F, 0.0F, 1.0F };
    spectrum::SampledSpectrum value { 0.0F };
    spectrum::SampledSpectrum projected { 0.0F };
    float density { 0.0F };
    spectrum::SampledSpectrum densities { 0.0F };
    bool dispersed { false };
    Lobe lobe { Lobe::Diffuse };
    float roughness { 0.0F };
    bool specular { false };
    bool diffuse { false };
    std::uint32_t closure { 0 };
    std::uint32_t label { kNoLabel };

    MOYA_KERNEL bool found() const {
        return density > 0.0F;
    }
};

};  // namespace v3d::moya::kernel::bsdf
