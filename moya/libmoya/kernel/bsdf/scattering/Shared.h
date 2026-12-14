/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/scattering/Fibre.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

namespace v3d::moya::kernel::bsdf::scattering {

/**
 * What a BSDF holds that every model reads beside its closure. A microfacet lobe's energy
 * compensation reads the albedo tables. A thin film's interference and a dispersive dielectric's
 * index read the wavelengths, and a dispersive dielectric weighs them by the path's chances. A
 * hair scatters by the fibre. It refers to the BSDF's own, and lives no longer than a call.
 **/
struct Shared {
    const Albedos & albedos;
    const spectrum::SampledWavelengths & wavelengths;
    const spectrum::SampledSpectrum & chances;
    const Fibre & fibre;
};

};  // namespace v3d::moya::kernel::bsdf::scattering
