/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Flattened.h>
#include <moya/libmoya/kernel/bsdf/reflectance/F82.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/scattering/Hair.h>
#include <moya/libmoya/kernel/bsdf/Layering.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/program/Hair.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/program/Run.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Hair.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/MaterialClosure.h>
#include <moya/libmoya/kernel/surface/Normal.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/texture/Untextured.h>

#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/**
 * Where a flattened tree is added at a shading point, its hair placed as a hair's material places
 * its fibre. On a curve the fibre runs along the point's frame, met at minus the point's place
 * across it. On any other surface it runs along the tangent frame Surfaces gives the point.
 **/
MOYA_KERNEL inline Flattened::Place placeOf(const surface::Surfaces & surfaces, const surface::ShadingPoint & point, const glm::vec3 & outgoing) {
    const surface::Frame tangents = surfaces.tangentFrame(point);
    const bool curved = glm::dot(point.fibre, point.fibre) > 0.0F;
    return Flattened::Place { .tangents = tangents, .fibre = curved ? point.frame : tangents, .offset = -point.across, .outgoing = outgoing };
}

/**
 * Adds the closures a closured material's group gives at a shading point to a BSDF, and gives
 * whether the group ran. It runs only through a texture access that runs groups, and never for a
 * material that is not closured. The program runs first, so the registers hold the group's inputs.
 **/
template <texture::Texels X>
MOYA_KERNEL bool closed([[maybe_unused]] Bsdf & out, [[maybe_unused]] const surface::Surfaces & surfaces, [[maybe_unused]] const X & textures,
    [[maybe_unused]] const surface::ShadingPoint & point, [[maybe_unused]] const surface::Material & material, [[maybe_unused]] const spectrum::RgbTable & table,
    [[maybe_unused]] const spectrum::SampledWavelengths & wavelengths, [[maybe_unused]] const glm::vec3 & outgoing) {
    if constexpr (requires(float * floats) { textures.shade(0U, surfaces, point, floats, 0U, floats, 0U); }) {
        if (material.closured == 0U || material.closureInputs + material.closureInputCount > program::kRegisters) {
            return false;
        }
        float registers[program::kRegisters] {};
        program::run(surfaces, textures, point, material.program, registers);
        float flat[kFlattenedFloats] {};
        if (!textures.shade(material.closureGroup, surfaces, point, registers + material.closureInputs, material.closureInputCount, flat, kFlattenedFloats)) {
            return false;
        }
        Flattened::add(out, flat, kFlattenedFloats, table, wavelengths, placeOf(surfaces, point, outgoing));
        return true;
    } else {
        return false;
    }
}

/**
 * Adds the closures a flattened material's program gives at a shading point to a BSDF: the tree
 * its registers hold from the first after it runs. A thin-walled material's dielectrics are thin.
 **/
template <texture::Texels X>
MOYA_KERNEL void programmed(Bsdf & out, const surface::Surfaces & surfaces, const X & textures, const surface::ShadingPoint & point,
    const surface::Material & material, const spectrum::RgbTable & table, const spectrum::SampledWavelengths & wavelengths, const glm::vec3 & outgoing) {
    float registers[program::kRegisters] {};
    const std::uint64_t mark = texture::started(textures);
    program::run(surfaces, textures, point, material.program, registers);
    texture::finished(textures, texture::Work::Program, mark);
    Flattened::Place place = placeOf(surfaces, point, outgoing);
    place.thin = material.surface.thinWalled != 0U;
    Flattened::add(out, registers, program::kRegisters, table, wavelengths, place);
}

/**
 * Adds the closures of a closured material's group where it runs, or of a flattened material's
 * program, to a BSDF, and gives whether either did.
 **/
template <texture::Texels X>
MOYA_KERNEL bool treed(Bsdf & out, const surface::Surfaces & surfaces, const X & textures, const surface::ShadingPoint & point, const surface::Material & material,
    const spectrum::RgbTable & table, const spectrum::SampledWavelengths & wavelengths, const glm::vec3 & outgoing) {
    if (closed(out, surfaces, textures, point, material, table, wavelengths, outgoing)) {
        return true;
    }
    if (material.flattened == 0U) {
        return false;
    }
    programmed(out, surfaces, textures, point, material, table, wavelengths, outgoing);
    return true;
}

/**
 * The BSDF at a shading point, at a path's wavelengths: the closures its material names, or one
 * diffuse closure for a surface with no material. The surface's colour is the geometry's `Cs`
 * primvar, which overrides its material's as RI's does, or its material's surface node's `Cs`,
 * or a mid grey. The colour is in ACEScg, and becomes a reflectance through the RGB-to-spectrum
 * table. A diffuse closure's or a mirror's weight is that reflectance times its scale. An
 * Oren-Nayar lobe's weight is its scale, its colour that reflectance and its roughness its
 * material closure's. A conductor's weight is its scale, and it reflects that reflectance at
 * normal incidence, tinted towards grazing by its F82 tint. A dielectric's weight is its scale,
 * and it takes its index and whether it is thin-walled. A microfacet lobe reads the albedo
 * tables.
 *
 * outside is the index of refraction of the medium on the side the surface's normal faces. A
 * dielectric's index is taken relative to it. A path walking the subsurface of a layered
 * material meets the surface from inside, as Layering::walk() gives it.
 *
 * A layered material's closures are OpenPBR's, as Layering adds them for light leaving along
 * outgoing, of the parameters its program gives. The geometry's `Cs` primvar overrides its base
 * colour. The program reads its images through a device's texture access. The coat works in the
 * frame about the coat's normal and tangent, and every other closure in the frame about the
 * surface's, each as surface::frameAbout() makes it from the tangent frame Surfaces gives the
 * point.
 *
 * A hair's material is one hair closure of weight one, of the parameters its program gives. It
 * meets the fibre at minus the point's place across a curve, since the model's offset is positive
 * where the normal leans towards the bitangent away from the direction light leaves. On a curve it
 * works in the point's frame, whose tangent runs along the fibre. On any other surface it works in
 * the tangent frame Surfaces gives the point, at an offset of zero.
 *
 * A closured material's closures are those its group of OSL shaders gives at the point, flattened
 * and added as Flattened adds them, after its program has gathered the group's inputs. That needs a
 * texture access that runs groups. Through any other, or where the group does not run, the
 * material's own closures make the BSDF, as they do for any material that is neither layered nor
 * a hair's.
 *
 * A flattened material's closures are the tree its program gives in its registers, from the
 * first, added as Flattened adds them, on every device.
 **/
template <texture::Texels X>
MOYA_KERNEL Bsdf atSurface(const surface::Surfaces & surfaces, const X & textures, const surface::ShadingPoint & point, const spectrum::RgbTable & table,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, then whether walking
    const Albedos & albedos, const spectrum::SampledWavelengths & wavelengths, const glm::vec3 & outgoing, float outside = 1.0F, bool walking = false) {
    const surface::Material none;
    const surface::Material & material = point.material != surface::kNoMaterial ? surfaces.materials[point.material] : none;
    glm::vec3 colour { 0.5F };
    float primvar[3] {};
    const bool painted = surfaces.read(point, surface::kColour, primvar, 3U);
    if (painted) {
        colour = glm::vec3 { primvar[0], primvar[1], primvar[2] };
    } else if (material.coloured != 0U) {
        colour = material.colour;
    }
    Bsdf out;
    out.albedos = albedos;
    out.wavelengths = wavelengths;
    out.frame = point.frame;
    out.coatFrame = point.frame;
    out.geometric = point.geometric;
    out.outside = outside;
    if (material.haired != 0U) {
        const surface::Hair hair = material.program.count != 0U ? program::evaluateHair(surfaces, textures, point, material.program) : material.hair;
        const std::uint64_t mark = texture::started(textures);
        const bool curved = glm::dot(point.fibre, point.fibre) > 0.0F;
        out.frame = curved ? point.frame : surfaces.tangentFrame(point);
        out.coatFrame = out.frame;
        out.fibre = scattering::Hair::fibre(hair, table, wavelengths, -point.across);
        Closure closure;
        closure.model = Model::Hair;
        closure.weight = spectrum::SampledSpectrum(1.0F);
        closure.roughness = std::sqrt(out.fibre.variance[0]);
        out.add(closure);
        texture::finished(textures, texture::Work::Hair, mark);
        return out;
    }
    if (treed(out, surfaces, textures, point, material, table, wavelengths, outgoing)) {
        return out;
    }
    if (material.layered != 0U) {
        surface::OpenPbr layers = material.surface;
        if (material.program.count != 0U) {
            layers = program::evaluate(surfaces, textures, point, material.program);
            layers.thinWalled = material.surface.thinWalled;
        }
        if (painted) {
            layers.baseColour = colour;
        }
        const surface::Frame tangents = surfaces.tangentFrame(point);
        out.frame = surface::frameAbout(tangents, layers.geometryNormal, layers.geometryTangent, point.geometric, outgoing);
        out.coatFrame = surface::frameAbout(tangents, layers.geometryCoatNormal, layers.geometryCoatTangent, point.geometric, outgoing);
        if (walking) {
            Layering::walk(out, layers, wavelengths);
            return out;
        }
        Layering::add(out, layers, table, wavelengths, std::fabs(glm::dot(outgoing, out.frame.normal)), std::fabs(glm::dot(outgoing, out.coatFrame.normal)));
        return out;
    }
    const spectrum::SampledSpectrum reflectance = spectrum::reflectance(table, colour, wavelengths);
    for (std::uint32_t i = 0; i < material.count && i < surface::kMostMaterialClosures; ++i) {
        const surface::MaterialClosure & named = material.closures[i];
        if (named.model != Model::Conductor && named.model != Model::Dielectric && named.model != Model::OrenNayar) {
            out.add(named.model, reflectance * named.scale);
            continue;
        }
        Closure closure;
        closure.model = named.model;
        closure.weight = spectrum::SampledSpectrum(named.scale);
        closure.alpha = scattering::Ggx::alphas(named.roughness, named.anisotropy);
        if (named.model == Model::OrenNayar) {
            closure.colour = reflectance;
            closure.roughness = named.roughness;
        } else if (named.model == Model::Conductor) {
            closure.fresnel = reflectance::F82 { .normal = reflectance, .tint = spectrum::reflectance(table, named.tint, wavelengths) };
        } else {
            closure.ior = named.ior / outside;
            closure.thin = named.thin != 0U;
        }
        out.add(closure);
    }
    return out;
}

/** The BSDF at a shading point with no textures, so each image gives its default. **/
MOYA_KERNEL inline Bsdf atSurface(const surface::Surfaces & surfaces, const surface::ShadingPoint & point, const spectrum::RgbTable & table,
    const Albedos & albedos, const spectrum::SampledWavelengths & wavelengths, const glm::vec3 & outgoing) {
    return atSurface(surfaces, texture::Untextured {}, point, table, albedos, wavelengths, outgoing);
}

};  // namespace v3d::moya::kernel::bsdf
