/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/scattering/Conductor.h>
#include <scripts/portable/metal/shade/Answer.h>
#include <scripts/portable/metal/shade/Question.h>

#include <cstdint>

namespace v3d::trial {

/**
 * The value of moya's conductor for one question, through the kernel's own headers. The CPU, the
 * Metal compiler and the Clang that writes SPIR-V all compile this function.
 **/
inline Answer evaluate(const Question & question, const v3d::moya::kernel::bsdf::Albedos & albedos) {
    v3d::moya::kernel::bsdf::Closure closure;
    closure.model = v3d::moya::kernel::bsdf::Model::Conductor;
    closure.alpha = glm::vec2 { question.alpha[0], question.alpha[1] };
    v3d::moya::kernel::spectrum::SampledWavelengths wavelengths;
    for (int i = 0; i < v3d::moya::kernel::spectrum::kSamples; ++i) {
        // four wavelengths, and a metal whose reflectance differs at each
        wavelengths.lambda[i] = 430.0F + (70.0F * static_cast<float>(i));
        wavelengths.pdf[i] = 1.0F;
        closure.fresnel.normal[i] = question.normal * (1.0F - (0.1F * static_cast<float>(i)));
        closure.fresnel.tint[i] = question.tint;
    }
    closure.film.thickness = question.film;
    closure.filmWeight = question.film > 0.0F ? 0.5F : 0.0F;
    const v3d::moya::kernel::spectrum::SampledSpectrum chances(1.0F);
    const v3d::moya::kernel::bsdf::scattering::Fibre fibre;
    const v3d::moya::kernel::bsdf::scattering::Shared shared { albedos, wavelengths, chances, fibre };
    const glm::vec3 outgoing { question.outgoing[0], question.outgoing[1], question.outgoing[2] };
    const glm::vec3 incoming { question.incoming[0], question.incoming[1], question.incoming[2] };
    const v3d::moya::kernel::spectrum::SampledSpectrum value =
        v3d::moya::kernel::bsdf::scattering::Conductor::evaluate(closure, shared, outgoing, incoming);
    Answer answer;
    answer.values[0] = value[0];
    answer.values[1] = value[1];
    answer.values[2] = value[2];
    answer.values[3] = value[3];
    return answer;
}

};  // namespace v3d::trial
