/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Drawn.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/Warp.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cmath>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * Lambert's diffuse reflection, in a frame whose z is the shading normal. It reflects into the
 * side of the surface light leaves towards, on either side, with the same value in every
 * direction. Its closure's weight is its reflectance.
 **/
struct Diffuse {
    /** The value for light from incoming leaving along outgoing, for a reflectance of one. **/
    MOYA_KERNEL static float evaluate(const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return outgoing.z * incoming.z > 0.0F ? kInversePi : 0.0F;
    }

    /** The density sample() draws incoming with: its cosine over pi, on outgoing's side. **/
    MOYA_KERNEL static float density(const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return outgoing.z * incoming.z > 0.0F ? std::fabs(incoming.z) * kInversePi : 0.0F;
    }

    /**
     * A direction light comes in from, on outgoing's side, drawn by its cosine from two random
     * numbers. The unit square is mapped onto the disk by Shirley and Chiu's concentric mapping,
     * and lifted onto the hemisphere.
     **/
    MOYA_KERNEL static glm::vec3 sample(const glm::vec3 & outgoing, const glm::vec2 & u) {
        const glm::vec2 disk = sample::concentric(u);
        const float lift = std::sqrt(std::fmax(0.0F, 1.0F - (disk.x * disk.x) - (disk.y * disk.y)));
        return glm::vec3 { disk.x, disk.y, outgoing.z < 0.0F ? -lift : lift };
    }

    /** The value for two directions, before the closure's weight. **/
    MOYA_KERNEL static spectrum::SampledSpectrum evaluate(const Closure & /*closure*/, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return spectrum::SampledSpectrum(evaluate(outgoing, incoming));
    }

    /** The density sample() draws incoming with, for outgoing. **/
    MOYA_KERNEL static float density(const Closure & /*closure*/, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return density(outgoing, incoming);
    }

    /** A direction light comes in from, on outgoing's side, drawn by the cosine. **/
    MOYA_KERNEL static Drawn sample(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec2 & u, float /*choice*/) {
        return Drawn { sample(outgoing, u), closure.lobe(false) };
    }

    /** The kind of bounce between two directions. **/
    MOYA_KERNEL static Lobe lobe(const Closure & closure, const Shared & /*shared*/, const glm::vec3 & outgoing, const glm::vec3 & incoming) {
        return closure.lobe(outgoing.z * incoming.z < 0.0F);
    }

    /** What it reflects at each wavelength, by which a BSDF estimates its albedo: all of it. **/
    MOYA_KERNEL static spectrum::SampledSpectrum reflects(const Closure & /*closure*/, const Shared & /*shared*/) {
        return spectrum::SampledSpectrum(1.0F);
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
