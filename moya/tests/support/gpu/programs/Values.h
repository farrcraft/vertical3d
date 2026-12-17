/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/light/LightSample.h>
#include <moya/libmoya/kernel/light/Pose.h>
#include <moya/libmoya/kernel/light/Sampling.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>

#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::tracing::values {

namespace kernel = v3d::moya::kernel;

/**
 * One case's inputs: a pair of directions and a draw for a BSDF, a point lit by a light of a
 * shape, and a sample of a ZSobol sequence. Its layout is the same on the host and the device.
 **/
struct Inputs {
    glm::vec3 normal { 0.0F, 0.0F, 1.0F };
    glm::vec3 outgoing { 0.0F, 0.0F, 1.0F };
    glm::vec3 incoming { 0.0F, 0.0F, 1.0F };
    glm::vec2 u { 0.5F };
    float choice { 0.5F };
    float wavelength { 0.5F };
    glm::vec3 from { 0.0F };
    std::uint32_t shape { 0 };
    glm::uvec2 pixel { 0U };
    std::uint32_t sample { 0 };
    std::uint32_t dimension { 0 };
};

/** What a case gives: the BSDF's value and density, its draw, the light's draw, and ZSobol's. **/
struct Values {
    float evaluated[kernel::spectrum::kSamples] {};
    float density { 0.0F };
    glm::vec3 drawn { 0.0F };
    float drawnValue[kernel::spectrum::kSamples] {};
    float drawnDensity { 0.0F };
    glm::vec3 lit { 0.0F };
    glm::vec3 towards { 0.0F };
    float litDensity { 0.0F };
    float pointDensity { 0.0F };
    glm::vec2 sobol { 0.0F };
};

/** What the values kernel reads and writes: the cases, and the values of each, one per item. **/
struct ValuesParams {
    kernel::Array<Inputs> inputs;
    kernel::Array<Values> values;
};

/** A BSDF of a diffuse, a rough conductor and a rough dielectric closure, about a normal. **/
MOYA_KERNEL inline kernel::bsdf::Bsdf bsdfOf(const Inputs & in) {
    namespace bsdf = kernel::bsdf;
    bsdf::Bsdf out;
    out.frame = kernel::surface::Frame::around(in.normal);
    out.coatFrame = out.frame;
    out.geometric = in.normal;
    out.wavelengths = kernel::spectrum::SampledWavelengths::visible(in.wavelength);
    out.add(bsdf::Model::Diffuse, kernel::spectrum::SampledSpectrum(0.4F));
    bsdf::Closure conductor;
    conductor.model = bsdf::Model::Conductor;
    conductor.weight = kernel::spectrum::SampledSpectrum(0.3F);
    conductor.alpha = glm::vec2 { 0.25F, 0.4F };
    conductor.fresnel.normal = kernel::spectrum::SampledSpectrum(0.9F);
    conductor.fresnel.tint = kernel::spectrum::SampledSpectrum(0.8F);
    out.add(conductor);
    bsdf::Closure dielectric;
    dielectric.model = bsdf::Model::Dielectric;
    dielectric.weight = kernel::spectrum::SampledSpectrum(0.3F);
    dielectric.alpha = glm::vec2 { 0.15F, 0.15F };
    dielectric.ior = 1.5F;
    out.add(dielectric);
    return out;
}

/** A light of a shape, one unit across, placed away from the origin. **/
MOYA_KERNEL inline kernel::light::Light lightOf(const Inputs & in) {
    kernel::light::Light out;
    out.shape = static_cast<kernel::light::Shape>(in.shape);
    out.size = glm::vec2 { 1.0F, 0.75F };
    return out;
}

/** The light's pose: moved to (1, 2, 3) and turned a quarter about z. **/
MOYA_KERNEL inline kernel::light::Pose poseOf() {
    const glm::mat4 toWorld { glm::vec4 { 0.0F, 1.0F, 0.0F, 0.0F }, glm::vec4 { -1.0F, 0.0F, 0.0F, 0.0F }, glm::vec4 { 0.0F, 0.0F, 1.0F, 0.0F },
        glm::vec4 { 1.0F, 2.0F, 3.0F, 1.0F } };
    return kernel::light::Pose::of(toWorld);
}

/** Copies a spectrum's values out. **/
MOYA_KERNEL inline void copied(const kernel::spectrum::SampledSpectrum & spectrum, float (&to)[kernel::spectrum::kSamples]) {
    for (int i = 0; i < kernel::spectrum::kSamples; ++i) {
        to[i] = spectrum[i];
    }
}

/** What one case gives, computed alike on the host and the device. **/
MOYA_KERNEL inline Values valuesOf(const Inputs & in) {
    Values out;
    const kernel::bsdf::Bsdf scattering = bsdfOf(in);
    copied(scattering.evaluate(in.outgoing, in.incoming), out.evaluated);
    out.density = scattering.density(in.outgoing, in.incoming);
    const kernel::bsdf::Sample drawn = scattering.sample(in.outgoing, in.u, in.choice);
    out.drawn = drawn.incoming;
    copied(drawn.value, out.drawnValue);
    out.drawnDensity = drawn.density;

    const kernel::light::Light light = lightOf(in);
    const kernel::light::Pose pose = poseOf();
    const kernel::light::LightSample lit = kernel::light::sample(light, pose, in.from, in.u);
    out.lit = lit.point;
    out.towards = lit.incoming;
    out.litDensity = lit.density;
    if (lit.found()) {
        out.pointDensity = kernel::light::density(light, pose, in.from, lit.point);
    }

    const kernel::sample::ZSobol sampler(64, glm::uvec2 { 640, 480 }, 7, 3);
    out.sobol = sampler.get2D(in.pixel, in.sample, in.dimension);
    return out;
}

};  // namespace v3d::moya::tracing::values
