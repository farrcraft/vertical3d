/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/library/Point.h>

#include <cstdint>

namespace v3d::moya::osl {

/**
 * The point OSL's shader globals are made from, for a ray's hit and the shading point the
 * surfaces made of it.
 *
 * - **P, N and Ng** are the shading point's position, shading normal and geometric normal. N is
 *   not turned to face the ray, and backfacing is 1 where the ray met the back of the surface.
 * - **I** is the ray's direction, of unit length, and changes nowhere across the footprint.
 * - **u and v** are the hit's parameters on its primitive. On a triangle they are the weights of
 *   its second and third corners, and dPdu and dPdv are its edges from the first corner to them,
 *   in the world. On any other primitive dPdu and dPdv are the shading frame's tangent and
 *   bitangent, and u and v do not change across the footprint.
 * - **The derivatives in x and y** are the changes along the footprint's two axes. dPdx and dPdy
 *   are the axes themselves. u's and v's changes are the parts of each axis along dPdu and dPdv.
 *   A point with a footprint of no area has none.
 * - **The time and the object's transformation** are the shading point's, at the hit's time.
 * - **The instance** is the innermost of the hit's chain.
 *
 * @param surfaces the surfaces the shading point was made by
 * @param hit the hit
 * @param ray the ray that met it
 * @param point the shading point the surfaces made of the hit
 * @param rayType the bits of the ray's types, as library::kRayTypes names them
 **/
library::Point globalsOf(const kernel::surface::Surfaces & surfaces, const kernel::geometry::Hit & hit, const kernel::geometry::Ray & ray,
    const kernel::surface::ShadingPoint & point, std::uint32_t rayType);

/**
 * The point OSL's shader globals are made from, for a shading point alone, as the other
 * globalsOf() makes it. I and the instance are the ones the point holds. A camera ray is of the
 * type `camera` and a shadow ray of the type `shadow`. Any other ray is of none of OSL's types,
 * since the point does not hold the kind of bounce that sent it.
 **/
library::Point globalsOf(const kernel::surface::Surfaces & surfaces, const kernel::surface::ShadingPoint & point);

};  // namespace v3d::moya::osl
