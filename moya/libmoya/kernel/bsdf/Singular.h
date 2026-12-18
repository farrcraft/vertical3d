/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/**
 * A direction a singular closure scatters into, what it carries along it with no cosine, and the
 * chance its sample takes that direction rather than another of the closure's.
 *
 * A dispersed one's chance differs with the wavelength that leads its sample. chances holds, at
 * each wavelength, the chance its sample would take the direction had that wavelength led, and
 * chance is the leading wavelength's. A wavelength whose own direction lies elsewhere has none.
 **/
struct Singular {
    glm::vec3 direction { 0.0F, 0.0F, 1.0F };
    spectrum::SampledSpectrum value { 1.0F };
    float chance { 1.0F };
    spectrum::SampledSpectrum chances { 1.0F };
    bool dispersed { false };
};

};  // namespace v3d::moya::kernel::bsdf
