/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The conductor's evaluation for the Clang that writes SPIR-V. Each value is an argument, because
// SPIR-V for shaders holds no pointer in memory. Translated.ll calls this function once for each
// thread, and the optimizer inlines it there.

#include <scripts/portable/metal/shade/Evaluate.h>

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - a question's values, in order
extern "C" __attribute__((always_inline)) void v3dTrialEvaluate(float outgoingX, float outgoingY, float outgoingZ, float incomingX, float incomingY,
    float incomingZ, float alphaX, float alphaY, float normal, float tint, float film, const float * directional, const float * average, float * out) {
    v3d::moya::kernel::bsdf::Albedos albedos;
    albedos.cosines = v3d::trial::kAlbedoPoints;
    albedos.roughnesses = v3d::trial::kAlbedoPoints;
    albedos.directional.data = directional;
    albedos.average.data = average;
    const v3d::trial::Question question { { outgoingX, outgoingY, outgoingZ }, { incomingX, incomingY, incomingZ }, { alphaX, alphaY }, normal, tint, film };
    const v3d::trial::Answer answer = v3d::trial::evaluate(question, albedos);
    out[0] = answer.values[0];
    out[1] = answer.values[1];
    out[2] = answer.values[2];
    out[3] = answer.values[3];
}
