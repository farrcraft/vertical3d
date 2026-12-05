/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/geometry/subdivision/Surface.h>
#include <moya/libmoya/geometry/subdivision/Tessellation.h>
#include <moya/libmoya/geometry/Triangulate.h>
#include <moya/libmoya/scene/Declaration.h>

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <vector>

namespace v3d::moya::geometry::internal {

/**
 * A primvar's values laid out as shading reads them: one value for the whole geometry when it
 * holds none per primitive, or that many for each primitive.
 **/
struct Spread {
    std::uint32_t perPrimitive { 0 };
    std::vector<float> values;
};

/**
 * A mesh's primvar spread over its triangles. A constant value is the mesh's, a uniform one is
 * each triangle's face's, and a varying, vertex or face-varying one is read at each corner.
 *
 * @return the spread, or why the values are of another count than the class gives
 **/
[[nodiscard]] std::expected<Spread, v3d::type::Failure> spreadOverMesh(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    const Triangles & triangles,
    const std::vector<std::int32_t> & indices, std::size_t points, std::size_t faces);

/**
 * A subdivision surface's primvar spread over the triangles of a tessellation, as the surface
 * evaluates it at each place. A constant value is the surface's.
 *
 * @return the spread, or why the values are of another count than the class gives
 **/
[[nodiscard]] std::expected<Spread, v3d::type::Failure> spreadOverSurface(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    const subdivision::Surface & surface, const subdivision::Tessellation & tessellation);

/**
 * A point cloud's primvar: a constant or uniform value is the cloud's, and a varying or vertex
 * one is each point's.
 *
 * @return the spread, or why not: the values are of another count than the class gives, or the
 *         primvar is face-varying, which a point cloud has no faces for
 **/
[[nodiscard]] std::expected<Spread, v3d::type::Failure> spreadOverPoints(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    std::size_t points);

/**
 * A quadric's primvar, which is constant or uniform: one value for the whole quadric.
 *
 * @return the spread, or why not: the values are of another count than one, or the primvar is
 *         varying, vertex or face-varying, which a quadric does not yet hold
 **/
[[nodiscard]] std::expected<Spread, v3d::type::Failure> spreadOverQuadric(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width);

/**
 * Curves' primvar spread over their segments: a constant value is the curves', and a uniform one
 * is each segment's curve's.
 *
 * @param curves the curve each segment was cut from
 * @return the spread, or why not: the values are of another count than the class gives, or the
 *         primvar is varying, vertex or face-varying, which curves do not yet hold
 **/
[[nodiscard]] std::expected<Spread, v3d::type::Failure> spreadOverCurves(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    const std::vector<std::uint32_t> & curves, std::size_t curveCount);

};  // namespace v3d::moya::geometry::internal
