/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * The ray types a shader's raytype() names, in the order of their bits: the first is bit 0, the
 * second bit 1, and so on. They are the names Cycles gives its ray types.
 **/
inline constexpr const char * const kRayTypes[] = { "camera", "reflection", "refraction", "diffuse", "glossy", "singular", "transparent", "shadow", "volume_scatter" };

/** The bit of each ray type, as raytype() gives it for the name of the same place in kRayTypes. **/
inline constexpr std::uint32_t kCameraRay = 1U << 0U;
inline constexpr std::uint32_t kReflectionRay = 1U << 1U;
inline constexpr std::uint32_t kRefractionRay = 1U << 2U;
inline constexpr std::uint32_t kDiffuseRay = 1U << 3U;
inline constexpr std::uint32_t kGlossyRay = 1U << 4U;
inline constexpr std::uint32_t kSingularRay = 1U << 5U;
inline constexpr std::uint32_t kTransparentRay = 1U << 6U;
inline constexpr std::uint32_t kShadowRay = 1U << 7U;
inline constexpr std::uint32_t kVolumeScatterRay = 1U << 8U;

/** An instance, geometry or primitive a point does not have. **/
inline constexpr std::uint32_t kNone = 0xFFFFFFFFU;

/**
 * A shading point as moya_osl reads it, in world space, which OSL's shader globals are made from.
 * Each vector is three floats, x, y and z. A matrix is sixteen floats, column after column, as
 * glm and Imath both lay one out.
 *
 * The derivatives in x and y are the changes across the point's footprint, along its first axis
 * and its second.
 **/
struct Point {
    float position[3] {};
    float dPdx[3] {};
    float dPdy[3] {};

    /** The direction the ray travelled to reach the point, of unit length. **/
    float incident[3] {};

    /** The shading normal and the surface's own normal, each of unit length. **/
    float normal[3] { 0.0F, 0.0F, 1.0F };
    float geometric[3] { 0.0F, 0.0F, 1.0F };

    /** The point's parameters on its primitive, and their changes across the footprint. **/
    float u { 0.0F };
    float dudx { 0.0F };
    float dudy { 0.0F };
    float v { 0.0F };
    float dvdx { 0.0F };
    float dvdy { 0.0F };

    /** How the position changes as u and as v increase. **/
    float dPdu[3] {};
    float dPdv[3] {};

    float time { 0.0F };

    /** The transformation from the geometry's own space into the world, at the time. **/
    float toWorld[16] { 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F };

    /** The bits of the ray's types, as kRayTypes names them. **/
    std::uint32_t rayType { kCameraRay };

    /** 1 when the ray met the side the geometric normal faces away from. **/
    std::uint32_t backfacing { 0 };

    /** The innermost instance that places the surface, by its index in the scene. **/
    std::uint32_t instance { kNone };

    /** The geometry and its primitive, by their places in the surfaces moya shades. **/
    std::uint32_t geometry { kNone };
    std::uint32_t primitive { kNone };

    /** The weight of each corner of a triangle at the position, which a primvar is read with. **/
    float weights[3] { 1.0F, 0.0F, 0.0F };
};

};  // namespace v3d::moya::osl::library
