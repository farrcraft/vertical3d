/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The conductor's evaluation with its tables reached through pointers that a buffer holds, as a
// renderer's stage reaches its scene. Shade.metal is given the same tables as arguments, where the
// compiler can see that they are in device memory. metal.sh prepares this file as it does that one.

#include <scripts/portable/metal/shade/Evaluate.h>

// Fills the structure on the GPU, so that its pointers are as the GPU's own code writes them.
V3D_ENTRY void hold(const device float * directional [[buffer(0)]], const device float * average [[buffer(1)]],
    device v3d::moya::kernel::bsdf::Albedos * held [[buffer(2)]]) {
    v3d::moya::kernel::bsdf::Albedos albedos;
    albedos.cosines = v3d::trial::kAlbedoPoints;
    albedos.roughnesses = v3d::trial::kAlbedoPoints;
    albedos.directional.data = directional;
    albedos.directional.size = v3d::trial::kAlbedoPoints * v3d::trial::kAlbedoPoints;
    albedos.average.data = average;
    albedos.average.size = v3d::trial::kAlbedoPoints;
    held[0] = albedos;
}

V3D_ENTRY void shade(const device v3d::trial::Question * questions [[buffer(0)]], device v3d::trial::Answer * answers [[buffer(1)]],
    const device v3d::moya::kernel::bsdf::Albedos * held [[buffer(2)]], uint at [[thread_position_in_grid]]) {
    const v3d::moya::kernel::bsdf::Albedos albedos = held[0];
    const v3d::trial::Question question = questions[at];
    answers[at] = v3d::trial::evaluate(question, albedos);
}
