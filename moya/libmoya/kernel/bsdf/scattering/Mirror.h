/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * Perfect specular reflection, in a frame whose z is the shading normal. Light from one direction
 * leaves along one other, its reflection about the normal, on the same side. Its closure's weight
 * is the share of light it reflects.
 **/
struct Mirror {
    /** The direction light comes in from for outgoing: its reflection about the normal. **/
    MOYA_KERNEL static glm::vec3 sample(const glm::vec3 & outgoing) {
        return glm::vec3 { -outgoing.x, -outgoing.y, outgoing.z };
    }

    /** Where it scatters outgoing: all of it, along its reflection. **/
    MOYA_KERNEL static Singular scatter(const Closure & /*closure*/, const Shared & /*shared*/, const glm::vec3 & outgoing, float /*choice*/) {
        Singular out;
        out.direction = sample(outgoing);
        return out;
    }

    /** What it reflects at each wavelength, by which a BSDF estimates its albedo: all of it. **/
    MOYA_KERNEL static spectrum::SampledSpectrum reflects(const Closure & /*closure*/, const Shared & /*shared*/) {
        return spectrum::SampledSpectrum(1.0F);
    }
};

};  // namespace v3d::moya::kernel::bsdf::scattering
