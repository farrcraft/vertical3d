/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/integrate/opacity/Clear.h>
#include <moya/libmoya/kernel/integrate/opacity/Opacity.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>

namespace v3d::moya::kernel::integrate::opacity {

/**
 * The filter of a shadow ray: each surface it meets lets one minus its opacity through, and the
 * share it carries past them all is passing. A blended surface lets the share clearAt() gives
 * through, and the share of each wavelength past them all is tint. A hit counts once nothing
 * passes.
 **/
template <texture::Texels X>
struct Passing {
    const surface::Surfaces & surfaces;
    const X & textures;
    const spectrum::RgbTable & table;
    const spectrum::SampledWavelengths & wavelengths;
    geometry::Ray ray;
    float passing { 1.0F };
    spectrum::SampledSpectrum tint { 1.0F };

    MOYA_KERNEL bool counts(const geometry::Hit & hit) {
        if (blendedAt(surfaces, hit)) {
            tint *= clearAt(surfaces, textures, table, wavelengths, hit, ray);
            return tint.black();
        }
        passing *= 1.0F - opacityAt(surfaces, textures, hit, ray);
        return !(passing > 0.0F);
    }
};

};  // namespace v3d::moya::kernel::integrate::opacity
