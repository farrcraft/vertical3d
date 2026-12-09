/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Globals.h>

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/library/Point.h>

#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::osl {

namespace {

/** The least determinant of two directions' dot products. Below it the two are parallel. **/
constexpr float kLeastDeterminant = 1.0e-20F;

/** The columns of a matrix, and the rows of each. **/
constexpr int kColumns = 4;

void assign(const glm::vec3 & from, float (&to)[3]) {
    to[0] = from.x;
    to[1] = from.y;
    to[2] = from.z;
}

/**
 * The parts of a vector along two directions whose sum comes nearest it, from their dot products,
 * or none where the directions are parallel.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the vector, then the two directions
void along(const glm::vec3 & vector, const glm::vec3 & first, const glm::vec3 & second, float & onFirst, float & onSecond) {
    const float ff = glm::dot(first, first);
    const float fs = glm::dot(first, second);
    const float ss = glm::dot(second, second);
    const float determinant = (ff * ss) - (fs * fs);
    onFirst = 0.0F;
    onSecond = 0.0F;
    if (!(std::fabs(determinant) > kLeastDeterminant)) {
        return;
    }
    const float dotFirst = glm::dot(vector, first);
    const float dotSecond = glm::dot(vector, second);
    onFirst = ((dotFirst * ss) - (dotSecond * fs)) / determinant;
    onSecond = ((dotSecond * ff) - (dotFirst * fs)) / determinant;
}

};  // namespace

library::Point globalsOf(const kernel::surface::Surfaces & surfaces, const kernel::geometry::Hit & hit, const kernel::geometry::Ray & ray,
    const kernel::surface::ShadingPoint & point, std::uint32_t rayType) {
    library::Point out;
    assign(point.position, out.position);
    assign(point.footprint.major, out.dPdx);
    assign(point.footprint.minor, out.dPdy);
    const glm::vec3 direction = glm::dot(ray.direction, ray.direction) > 0.0F ? glm::normalize(ray.direction) : ray.direction;
    assign(direction, out.incident);
    assign(point.shading, out.normal);
    assign(point.geometric, out.geometric);
    out.u = point.uv.x;
    out.v = point.uv.y;
    out.time = point.time;
    for (int column = 0; column < kColumns; ++column) {
        for (int row = 0; row < kColumns; ++row) {
            out.toWorld[(column * kColumns) + row] = point.toWorld[column][row];
        }
    }
    out.rayType = rayType;
    out.backfacing = point.front ? 0U : 1U;
    out.instance = hit.depth > 0U && hit.depth <= kernel::geometry::kInstanceDepth ? hit.instances[hit.depth - 1U] : library::kNone;
    if (!point.found()) {
        return out;
    }
    out.geometry = point.geometry;
    out.primitive = point.primitive;
    assign(point.weights, out.weights);

    glm::vec3 alongU = point.frame.tangent;
    glm::vec3 alongV = point.frame.bitangent;
    const bool triangle = surfaces.geometries[point.geometry].form == kernel::geometry::primitive::Form::Triangles;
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

};  // namespace v3d::moya::osl
