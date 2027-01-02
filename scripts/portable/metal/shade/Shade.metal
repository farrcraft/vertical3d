/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The conductor's evaluation as a compute kernel. metal.sh preprocesses this file with the
// kernel's headers and rewrites what Metal's language needs rewritten, then compiles the result.
// V3D_ENTRY becomes Metal's own word for an entry, which is also the name of moya's namespace.

#include <scripts/portable/metal/shade/Evaluate.h>

V3D_ENTRY void shade(const device v3d::trial::Question * questions [[buffer(0)]], device v3d::trial::Answer * answers [[buffer(1)]],
    const device float * directional [[buffer(2)]], const device float * average [[buffer(3)]], uint at [[thread_position_in_grid]]) {
    v3d::moya::kernel::bsdf::Albedos albedos;
    albedos.cosines = v3d::trial::kAlbedoPoints;
    albedos.roughnesses = v3d::trial::kAlbedoPoints;
    albedos.directional.data = directional;
    albedos.directional.size = v3d::trial::kAlbedoPoints * v3d::trial::kAlbedoPoints;
    albedos.average.data = average;
    albedos.average.size = v3d::trial::kAlbedoPoints;
    const v3d::trial::Question question = questions[at];
    answers[at] = v3d::trial::evaluate(question, albedos);
}
