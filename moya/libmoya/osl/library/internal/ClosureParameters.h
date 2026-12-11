/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// The closures moya_osl registers, which moya_osl compiles for the CPU and LLVM's Clang compiles as
// CUDA into moya's services, so it reads only OSL's closure headers.

#include <OSL/oslclosure.h>
#include <OSL/oslconfig.h>

#include <cstdint>

namespace v3d::moya::osl::library::internal {

/** The closures moya_osl registers with OSL: the id of each, and the parameters it takes. **/
struct ClosureParameters {
    /** The id each closure is registered with. OSL's ids for sums and products lie below zero. **/
    enum Id : std::uint8_t {
        kDiffuse = 1,
        kOrenNayar,
        kTranslucent,
        kMicrofacet,
        kReflection,
        kRefraction,
        kTransparent,
        kEmission,
        kBackground,
        kHoldout,
        kMxOrenNayar,
        kMxBurley,
        kMxSheen,
        kMxTranslucent,
        kMxDielectric,
        kMxConductor,
        kMxSchlick,
        kMxTransparent,
        kMxSubsurface,
        kMxUniformEdf,
        kMxAnisotropicVdf,
        kMxMediumVdf,
        kMxHair,
        kLayer
    };

    /** The parameters of a closure of none. **/
    struct Nothing {
        int unused { 0 };
    };

    /** diffuse and translucent: a normal. **/
    struct Normal {
        OSL::Vec3 N;
        OSL::ustringhash label;
    };

    /** oren_nayar: a normal and sigma. **/
    struct Sigma {
        OSL::Vec3 N;
        float sigma { 0.0F };
        OSL::ustringhash label;
    };

    /** microfacet. **/
    struct Microfacet {
        OSL::ustringhash distribution;
        OSL::Vec3 N;
        OSL::Vec3 U;
        float xalpha { 0.0F };
        float yalpha { 0.0F };
        float eta { 0.0F };
        int refract { 0 };
        OSL::ustringhash label;
    };

    /** reflection and refraction: a normal and an index. **/
    struct Indexed {
        OSL::Vec3 N;
        float eta { 0.0F };
        OSL::ustringhash label;
    };

    /** oren_nayar_diffuse_bsdf, burley_diffuse_bsdf and sheen_bsdf. **/
    struct Rough {
        OSL::Vec3 N;
        OSL::Color3 albedo;
        float roughness { 0.0F };
        OSL::ustringhash label;
        int energy_compensation { 0 };
    };

    /** translucent_bsdf. **/
    struct Albedo {
        OSL::Vec3 N;
        OSL::Color3 albedo;
        OSL::ustringhash label;
    };

    /** dielectric_bsdf. **/
    struct Dielectric {
        OSL::Vec3 N;
        OSL::Vec3 U;
        OSL::Color3 reflection_tint;
        OSL::Color3 transmission_tint;
        float roughness_x { 0.0F };
        float roughness_y { 0.0F };
        float ior { 0.0F };
        OSL::ustringhash distribution;
        OSL::ustringhash label;
        float thinfilm_thickness { 0.0F };
        float thinfilm_ior { 0.0F };
    };

    /** conductor_bsdf. **/
    struct Conductor {
        OSL::Vec3 N;
        OSL::Vec3 U;
        float roughness_x { 0.0F };
        float roughness_y { 0.0F };
        OSL::Color3 ior;
        OSL::Color3 extinction;
        OSL::ustringhash distribution;
        OSL::ustringhash label;
        float thinfilm_thickness { 0.0F };
        float thinfilm_ior { 0.0F };
    };

    /** generalized_schlick_bsdf. **/
    struct Schlick {
        OSL::Vec3 N;
        OSL::Vec3 U;
        OSL::Color3 reflection_tint;
        OSL::Color3 transmission_tint;
        float roughness_x { 0.0F };
        float roughness_y { 0.0F };
        OSL::Color3 f0;
        OSL::Color3 f90;
        float exponent { 0.0F };
        OSL::ustringhash distribution;
        OSL::ustringhash label;
        float thinfilm_thickness { 0.0F };
        float thinfilm_ior { 0.0F };
    };

    /** transparent and transparent_bsdf. **/
    struct Labelled {
        OSL::ustringhash label;
    };

    /** subsurface_bssrdf. **/
    struct Subsurface {
        OSL::Vec3 N;
        OSL::Color3 albedo;
        OSL::Color3 radius;
        float anisotropy { 0.0F };
        OSL::ustringhash label;
    };

    /** uniform_edf. **/
    struct Emittance {
        OSL::Color3 emittance;
        OSL::ustringhash label;
    };

    /** anisotropic_vdf. **/
    struct Anisotropic {
        OSL::Color3 albedo;
        OSL::Color3 extinction;
        float anisotropy { 0.0F };
        OSL::ustringhash label;
    };

    /** medium_vdf. **/
    struct Medium {
        OSL::Color3 albedo;
        float transmission_depth { 0.0F };
        OSL::Color3 transmission_color;
        float anisotropy { 0.0F };
        float ior { 0.0F };
        int priority { 0 };
        OSL::ustringhash label;
    };

    /** chiang_hair_bsdf, as stdosl.h declares it. **/
    struct Fibre {
        OSL::Vec3 N;
        OSL::Vec3 curve_direction;
        OSL::Color3 tint_R;
        OSL::Color3 tint_TT;
        OSL::Color3 tint_TRT;
        float ior { 0.0F };
        float longitudual_roughness_R { 0.0F };
        float longitudual_roughness_TT { 0.0F };
        float longitudual_roughness_TRT { 0.0F };
        float azimuthal_roughness_R { 0.0F };
        float azimuthal_roughness_TT { 0.0F };
        float azimuthal_roughness_TRT { 0.0F };
        float cuticle_angle { 0.0F };
        OSL::Color3 absorption_coefficient;
        OSL::ustringhash label;
    };

    /** layer: a top over a base. **/
    struct Layered {
        const OSL::ClosureColor * top { nullptr };
        const OSL::ClosureColor * base { nullptr };
    };
};

};  // namespace v3d::moya::osl::library::internal
