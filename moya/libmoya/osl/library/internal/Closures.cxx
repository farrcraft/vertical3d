/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Closures.h"

#include <OSL/genclosure.h>
#include <OSL/oslclosure.h>
#include <OSL/oslconfig.h>
#include <OSL/oslexec.h>
#include <OpenImageIO/strutil.h>
#include <OpenImageIO/typedesc.h>

#include <moya/libmoya/osl/library/internal/ClosureParameters.h>
#include <moya/libmoya/osl/library/internal/Flattener.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <utility>

namespace v3d::moya::osl::library::internal {

// a parameter by its field, and a keyword parameter named as its field is, as OSL's own macros
// give them
#define V3D_PARAMETER(type, record, field) parameter(type, offsetof(record, field), sizeof(record::field))
#define V3D_KEYWORD(type, record, field) parameter(type, offsetof(record, field), sizeof(record::field), #field)

void Closures::registerAll(OSL::ShadingSystem & system) {
    const OSL::TypeDesc vector = OSL::TypeVector;
    const OSL::TypeDesc colour = OSL::TypeColor;
    const OSL::TypeDesc number = OSL::TypeFloat;
    const OSL::TypeDesc integer = OSL::TypeInt;
    const OSL::TypeDesc text = OSL::TypeString;
    const OSL::TypeDesc closure = OSL::TypeDesc::PTR;

    add(system, "diffuse", kDiffuse, { V3D_PARAMETER(vector, Normal, N), V3D_KEYWORD(text, Normal, label), finished<Normal>() });
    add(system, "translucent", kTranslucent, { V3D_PARAMETER(vector, Normal, N), V3D_KEYWORD(text, Normal, label), finished<Normal>() });
    add(system, "oren_nayar", kOrenNayar,
        { V3D_PARAMETER(vector, Sigma, N), V3D_PARAMETER(number, Sigma, sigma), V3D_KEYWORD(text, Sigma, label), finished<Sigma>() });
    add(system, "microfacet", kMicrofacet,
        { V3D_PARAMETER(text, Microfacet, distribution), V3D_PARAMETER(vector, Microfacet, N), V3D_PARAMETER(vector, Microfacet, U),
            V3D_PARAMETER(number, Microfacet, xalpha), V3D_PARAMETER(number, Microfacet, yalpha), V3D_PARAMETER(number, Microfacet, eta),
            V3D_PARAMETER(integer, Microfacet, refract), V3D_KEYWORD(text, Microfacet, label), finished<Microfacet>() });
    add(system, "reflection", kReflection,
        { V3D_PARAMETER(vector, Indexed, N), V3D_PARAMETER(number, Indexed, eta), V3D_KEYWORD(text, Indexed, label), finished<Indexed>() });
    add(system, "refraction", kRefraction,
        { V3D_PARAMETER(vector, Indexed, N), V3D_PARAMETER(number, Indexed, eta), V3D_KEYWORD(text, Indexed, label), finished<Indexed>() });
    add(system, "transparent", kTransparent, { V3D_KEYWORD(text, Labelled, label), finished<Labelled>() });
    for (const auto & [name, id] : { std::pair { "emission", kEmission }, std::pair { "background", kBackground }, std::pair { "holdout", kHoldout } }) {
        add(system, name, id, { finished<Nothing>() });
    }
    for (const auto & [name, id] : { std::pair { "oren_nayar_diffuse_bsdf", kMxOrenNayar }, std::pair { "burley_diffuse_bsdf", kMxBurley },
             std::pair { "sheen_bsdf", kMxSheen } }) {
        add(system, name, id,
            { V3D_PARAMETER(vector, Rough, N), V3D_PARAMETER(colour, Rough, albedo), V3D_PARAMETER(number, Rough, roughness),
                V3D_KEYWORD(text, Rough, label), V3D_KEYWORD(integer, Rough, energy_compensation), finished<Rough>() });
    }
    add(system, "translucent_bsdf", kMxTranslucent,
        { V3D_PARAMETER(vector, Albedo, N), V3D_PARAMETER(colour, Albedo, albedo), V3D_KEYWORD(text, Albedo, label), finished<Albedo>() });
    add(system, "dielectric_bsdf", kMxDielectric,
        { V3D_PARAMETER(vector, Dielectric, N), V3D_PARAMETER(vector, Dielectric, U), V3D_PARAMETER(colour, Dielectric, reflection_tint),
            V3D_PARAMETER(colour, Dielectric, transmission_tint), V3D_PARAMETER(number, Dielectric, roughness_x), V3D_PARAMETER(number, Dielectric, roughness_y),
            V3D_PARAMETER(number, Dielectric, ior), V3D_PARAMETER(text, Dielectric, distribution), V3D_KEYWORD(text, Dielectric, label),
            V3D_KEYWORD(number, Dielectric, thinfilm_thickness), V3D_KEYWORD(number, Dielectric, thinfilm_ior), finished<Dielectric>() });
    add(system, "conductor_bsdf", kMxConductor,
        { V3D_PARAMETER(vector, Conductor, N), V3D_PARAMETER(vector, Conductor, U), V3D_PARAMETER(number, Conductor, roughness_x),
            V3D_PARAMETER(number, Conductor, roughness_y), V3D_PARAMETER(colour, Conductor, ior), V3D_PARAMETER(colour, Conductor, extinction),
            V3D_PARAMETER(text, Conductor, distribution), V3D_KEYWORD(text, Conductor, label), V3D_KEYWORD(number, Conductor, thinfilm_thickness),
            V3D_KEYWORD(number, Conductor, thinfilm_ior), finished<Conductor>() });
    add(system, "generalized_schlick_bsdf", kMxSchlick,
        { V3D_PARAMETER(vector, Schlick, N), V3D_PARAMETER(vector, Schlick, U), V3D_PARAMETER(colour, Schlick, reflection_tint),
            V3D_PARAMETER(colour, Schlick, transmission_tint), V3D_PARAMETER(number, Schlick, roughness_x), V3D_PARAMETER(number, Schlick, roughness_y),
            V3D_PARAMETER(colour, Schlick, f0), V3D_PARAMETER(colour, Schlick, f90), V3D_PARAMETER(number, Schlick, exponent),
            V3D_PARAMETER(text, Schlick, distribution), V3D_KEYWORD(text, Schlick, label), V3D_KEYWORD(number, Schlick, thinfilm_thickness),
            V3D_KEYWORD(number, Schlick, thinfilm_ior), finished<Schlick>() });
    add(system, "transparent_bsdf", kMxTransparent, { V3D_KEYWORD(text, Labelled, label), finished<Labelled>() });
    add(system, "subsurface_bssrdf", kMxSubsurface,
        { V3D_PARAMETER(vector, Subsurface, N), V3D_PARAMETER(colour, Subsurface, albedo), V3D_PARAMETER(colour, Subsurface, radius),
            V3D_PARAMETER(number, Subsurface, anisotropy), V3D_KEYWORD(text, Subsurface, label), finished<Subsurface>() });
    add(system, "uniform_edf", kMxUniformEdf, { V3D_PARAMETER(colour, Emittance, emittance), V3D_KEYWORD(text, Emittance, label), finished<Emittance>() });
    add(system, "anisotropic_vdf", kMxAnisotropicVdf,
        { V3D_PARAMETER(colour, Anisotropic, albedo), V3D_PARAMETER(colour, Anisotropic, extinction), V3D_PARAMETER(number, Anisotropic, anisotropy),
            V3D_KEYWORD(text, Anisotropic, label), finished<Anisotropic>() });
    add(system, "medium_vdf", kMxMediumVdf,
        { V3D_PARAMETER(colour, Medium, albedo), V3D_PARAMETER(number, Medium, transmission_depth), V3D_PARAMETER(colour, Medium, transmission_color),
            V3D_PARAMETER(number, Medium, anisotropy), V3D_PARAMETER(number, Medium, ior), V3D_PARAMETER(integer, Medium, priority),
            V3D_KEYWORD(text, Medium, label), finished<Medium>() });
    add(system, "chiang_hair_bsdf", kMxHair,
        { V3D_PARAMETER(vector, Fibre, N), V3D_PARAMETER(vector, Fibre, curve_direction), V3D_PARAMETER(colour, Fibre, tint_R),
            V3D_PARAMETER(colour, Fibre, tint_TT), V3D_PARAMETER(colour, Fibre, tint_TRT), V3D_PARAMETER(number, Fibre, ior),
            V3D_PARAMETER(number, Fibre, longitudual_roughness_R), V3D_PARAMETER(number, Fibre, longitudual_roughness_TT),
            V3D_PARAMETER(number, Fibre, longitudual_roughness_TRT), V3D_PARAMETER(number, Fibre, azimuthal_roughness_R),
            V3D_PARAMETER(number, Fibre, azimuthal_roughness_TT), V3D_PARAMETER(number, Fibre, azimuthal_roughness_TRT),
            V3D_PARAMETER(number, Fibre, cuticle_angle), V3D_PARAMETER(colour, Fibre, absorption_coefficient), V3D_KEYWORD(text, Fibre, label),
            finished<Fibre>() });
    // a layer's parameters are pointers to closures, whose size OSL takes
    add(system, "layer", kLayer,
        { V3D_PARAMETER(closure, Layered, top), V3D_PARAMETER(closure, Layered, base), finished<Layered>() });  // NOLINT(bugprone-sizeof-expression)
}

#undef V3D_KEYWORD
#undef V3D_PARAMETER

std::uint32_t Closures::Named::label(std::uint64_t hash) const {
    for (std::size_t i = 0; i < labels.size(); ++i) {
        if (labels[i] != nullptr && hash == OIIO::Strutil::strhash(labels[i])) {
            return static_cast<std::uint32_t>(i + 1U);
        }
    }
    return 0U;
}

void Closures::flatten(const OSL::ClosureColor * tree, float * out, std::span<const char * const> labels) {
    const Named named { .labels = labels };
    Flattener<Named> flattener(out, named);
    flattener.flatten(tree);
}

};  // namespace v3d::moya::osl::library::internal
