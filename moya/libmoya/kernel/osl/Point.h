/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::osl {

/**
 * The bit of each ray type, as raytype() gives it. Bit 0 is camera, then reflection, refraction,
 * diffuse, glossy, singular, transparent, shadow and volume_scatter, the names Cycles gives its
 * ray types.
 **/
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
 * A shading point as OSL reads it, in world space, which OSL's shader globals are made from. Each
 * vector is three floats, x, y and z. A matrix is sixteen floats, column after column, as glm and
 * Imath both lay one out.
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

    /** The bits of the ray's types. **/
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

/** The least determinant of two directions' dot products. Below it the two are parallel. **/
inline constexpr float kLeastEdgeDeterminant = 1.0e-20F;

/** The columns of a point's matrix, and the rows of each. **/
inline constexpr int kPointColumns = 4;

/** Three floats of a vector. **/
MOYA_KERNEL inline void assign(const glm::vec3 & from, float (&to)[3]) {
    to[0] = from.x;
    to[1] = from.y;
    to[2] = from.z;
}

/**
 * The parts of a vector along two directions whose sum comes nearest it, from their dot products,
 * or none where the directions are parallel.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the vector, then the two directions
MOYA_KERNEL inline void along(const glm::vec3 & vector, const glm::vec3 & first, const glm::vec3 & second, float & onFirst, float & onSecond) {
    const float ff = glm::dot(first, first);
    const float fs = glm::dot(first, second);
    const float ss = glm::dot(second, second);
    const float determinant = (ff * ss) - (fs * fs);
    onFirst = 0.0F;
    onSecond = 0.0F;
    if (!(std::fabs(determinant) > kLeastEdgeDeterminant)) {
        return;
    }
    const float dotFirst = glm::dot(vector, first);
    const float dotSecond = glm::dot(vector, second);
    onFirst = ((dotFirst * ss) - (dotSecond * fs)) / determinant;
    onSecond = ((dotSecond * ff) - (dotFirst * fs)) / determinant;
}

/**
 * The point OSL reads at a shading point of some ray types, which holds its ray's direction and
 * its instance.
 *
 * - **u and v are the point's parameters on its primitive.** On a triangle, dPdu and dPdv are its
 *   edges from the first corner to the second and the third, in the world. The derivatives of u
 *   and v are the parts of each axis of the footprint along them. On any other primitive
 *   dPdu and dPdv are the shading frame's tangent and bitangent, and u and v have no derivatives.
 * - **A point on no geometry** has no geometry, primitive or corner weights, and dPdu and dPdv are
 *   zero.
 **/
MOYA_KERNEL inline Point pointOf(const surface::Surfaces & surfaces, const surface::ShadingPoint & point, std::uint32_t rayType) {
    Point out;
    assign(point.position, out.position);
    assign(point.footprint.major, out.dPdx);
    assign(point.footprint.minor, out.dPdy);
    assign(point.incident, out.incident);
    assign(point.shading, out.normal);
    assign(point.geometric, out.geometric);
    out.u = point.uv.x;
    out.v = point.uv.y;
    out.time = point.time;
    for (int column = 0; column < kPointColumns; ++column) {
        for (int row = 0; row < kPointColumns; ++row) {
            out.toWorld[(column * kPointColumns) + row] = point.toWorld[column][row];
        }
    }
    out.rayType = rayType;
    out.backfacing = point.front ? 0U : 1U;
    out.instance = point.instance == geometry::kNoPrimitive ? kNone : point.instance;
    if (!point.found() || point.geometry >= surfaces.geometries.size) {
        return out;
    }
    out.geometry = point.geometry;
    out.primitive = point.primitive;
    assign(point.weights, out.weights);

    glm::vec3 alongU = point.frame.tangent;
    glm::vec3 alongV = point.frame.bitangent;
    const bool triangle = surfaces.geometries[point.geometry].form == geometry::primitive::Form::Triangles;
    if (triangle) {
        glm::vec3 corner[3];
        surfaces.corners(point.geometry, point.primitive, point.time, corner);
        const glm::mat3 turn { point.toWorld };
        alongU = turn * (corner[1] - corner[0]);
        alongV = turn * (corner[2] - corner[0]);
    }
    assign(alongU, out.dPdu);
    assign(alongV, out.dPdv);
    if (triangle) {
        along(point.footprint.major, alongU, alongV, out.dudx, out.dvdx);
        along(point.footprint.minor, alongU, alongV, out.dudy, out.dvdy);
    }
    return out;
}

/**
 * The point OSL reads at a shading point that holds its ray's direction, its instance and the
 * kinds of its ray. A camera ray's point is of the ray type camera, and a shadow ray's of shadow.
 * Any other point is of no ray type, since the shading point does not keep the kind of bounce.
 **/
MOYA_KERNEL inline Point pointOf(const surface::Surfaces & surfaces, const surface::ShadingPoint & point) {
    std::uint32_t rayType = 0;
    if ((point.ray & geometry::kCameraRay) != 0U) {
        rayType |= kCameraRay;
    }
    if ((point.ray & geometry::kShadowRay) != 0U) {
        rayType |= kShadowRay;
    }
    return pointOf(surfaces, point, rayType);
}

};  // namespace v3d::moya::kernel::osl
