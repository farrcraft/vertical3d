/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Flattened.h>
#include <moya/libmoya/kernel/bsdf/Layering.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/integrate/opacity/Opacity.h>
#include <moya/libmoya/kernel/program/Parameters.h>
#include <moya/libmoya/kernel/program/Run.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate::opacity {

/** Whether the surface a ray met is of a blended material. **/
MOYA_KERNEL inline bool blendedAt(const surface::Surfaces & surfaces, const geometry::Hit & hit) {
    const std::uint32_t named = surfaces.materialOf(hit);
    return named != surface::kNoMaterial && surfaces.materials[named].blended != 0U;
}

/**
 * The share of each wavelength that goes straight on past a hit on a blended material, for a ray
 * that is not stopped by a chance. That is one less the opacity where the material is cut away,
 * and the opacity times the share the material passes where it is there. The program runs once
 * for both, reading its images at their finest level.
 **/
template <texture::Texels X>
MOYA_KERNEL spectrum::SampledSpectrum clearAt(const surface::Surfaces & surfaces, const X & textures, const spectrum::RgbTable & table,
    const spectrum::SampledWavelengths & wavelengths, const geometry::Hit & hit, const geometry::Ray & ray) {
    const surface::Material & material = surfaces.materials[surfaces.materialOf(hit)];
    const surface::ShadingPoint point = surfaces.at(hit, ray);
    float opacity = material.surface.geometryOpacity;
    glm::vec3 clear { 0.0F };
    if (material.flattened != 0U) {
        float registers[program::kRegisters] {};
        program::run(surfaces, textures, point, material.program, registers);
        if (material.programmedOpacity != 0U && material.treeOpacity < program::kRegisters) {
            opacity = registers[material.treeOpacity];
        }
        clear = bsdf::Flattened::clear(registers, program::kRegisters);
    } else {
        const surface::OpenPbr layers = material.program.count != 0U ? program::evaluate(surfaces, textures, point, material.program) : material.surface;
        opacity = layers.geometryOpacity;
        clear = bsdf::Layering::clear(layers);
    }
    const spectrum::SampledSpectrum passed = spectrum::reflectance(table, clear, wavelengths);
    return spectrum::SampledSpectrum(1.0F) - ((spectrum::SampledSpectrum(1.0F) - passed) * heldOpacity(opacity));
}

};  // namespace v3d::moya::kernel::integrate::opacity
