/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/scattering/Fibre.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * What a BSDF holds that every model reads beside its closure: the albedo tables a microfacet
 * lobe's energy compensation reads, the wavelengths a thin film's interference reads, and the
 * fibre a hair scatters by. It refers to the BSDF's own, and lives no longer than a call.
 **/
struct Shared {
    const Albedos & albedos;
    const spectrum::SampledWavelengths & wavelengths;
    const Fibre & fibre;
};

};  // namespace v3d::moya::kernel::bsdf::scattering
