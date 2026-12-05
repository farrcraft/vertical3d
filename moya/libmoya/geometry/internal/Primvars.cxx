/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/internal/Primvars.h>

#include <moya/libmoya/geometry/subdivision/Surface.h>
#include <moya/libmoya/geometry/subdivision/Tessellation.h>
#include <moya/libmoya/geometry/Triangulate.h>
#include <moya/libmoya/scene/Declaration.h>

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::geometry::internal {

namespace {

/** Refuses values of another count than a class gives. **/
std::expected<void, v3d::type::Failure> expect(const std::vector<float> & values, std::size_t width, std::size_t elements, scene::Interpolation interpolation) {
    if (values.size() != elements * width) {
        return v3d::type::fail(std::string("a ") + scene::name(interpolation) + " primvar of " + std::to_string(values.size() / width) +
            " values where it needs " + std::to_string(elements));
    }
    return {};
}

/** Appends the element-th value of width floats. **/
void append(std::vector<float> & out, const std::vector<float> & values, std::size_t width, std::size_t element) {
    const auto from = values.begin() + static_cast<std::ptrdiff_t>(element * width);
    out.insert(out.end(), from, from + static_cast<std::ptrdiff_t>(width));
}

/** The one value of a constant primvar. **/
std::expected<Spread, v3d::type::Failure> constant(const std::vector<float> & values, std::size_t width) {
    return expect(values, width, 1, scene::Interpolation::Constant).transform([&values]() { return Spread { .perPrimitive = 0, .values = values }; });
}

};  // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the mesh's counts of points, then of faces
std::expected<Spread, v3d::type::Failure> spreadOverMesh(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width, const Triangles & triangles,
    const std::vector<std::int32_t> & indices, std::size_t points, std::size_t faces) {
    Spread out;
    switch (interpolation) {
        case scene::Interpolation::Constant:
            return constant(values, width);
        case scene::Interpolation::Uniform: {
            if (const std::expected<void, v3d::type::Failure> fits = expect(values, width, faces, interpolation); !fits) {
                return std::unexpected(fits.error());
            }
            out.perPrimitive = 1;
            for (const std::uint32_t face : triangles.faces) {
                append(out.values, values, width, face);
            }
            return out;
        }
        case scene::Interpolation::Varying:
        case scene::Interpolation::Vertex:
            if (const std::expected<void, v3d::type::Failure> fits = expect(values, width, points, interpolation); !fits) {
                return std::unexpected(fits.error());
            }
            out.perPrimitive = 3;
            for (const std::uint32_t corner : triangles.corners) {
                append(out.values, values, width, static_cast<std::size_t>(indices[corner]));
            }
            return out;
        case scene::Interpolation::FaceVarying:
            if (const std::expected<void, v3d::type::Failure> fits = expect(values, width, indices.size(), interpolation); !fits) {
                return std::unexpected(fits.error());
            }
            out.perPrimitive = 3;
            for (const std::uint32_t corner : triangles.corners) {
                append(out.values, values, width, corner);
            }
            return out;
    }
    return out;
}

std::expected<Spread, v3d::type::Failure> spreadOverSurface(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    const subdivision::Surface & surface, const subdivision::Tessellation & tessellation) {
    if (interpolation == scene::Interpolation::Constant) {
        return constant(values, width);
    }
    if (const std::expected<void, v3d::type::Failure> fits = expect(values, width, surface.count(interpolation), interpolation); !fits) {
        return std::unexpected(fits.error());
    }
    const std::vector<float> places = surface.at(values, width, interpolation, tessellation);
    Spread out { .perPrimitive = 3, .values = {} };
    out.values.reserve(tessellation.corners.size() * width);
    for (const std::uint32_t corner : tessellation.corners) {
        append(out.values, places, width, corner);
    }
    return out;
}

std::expected<Spread, v3d::type::Failure> spreadOverPoints(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    std::size_t points) {
    switch (interpolation) {
        case scene::Interpolation::Constant:
        case scene::Interpolation::Uniform:
            return constant(values, width);
        case scene::Interpolation::Varying:
        case scene::Interpolation::Vertex:
            return expect(values, width, points, interpolation).transform([&values]() { return Spread { .perPrimitive = 1, .values = values }; });
        case scene::Interpolation::FaceVarying:
            break;
    }
    return v3d::type::fail("a facevarying primvar on points, which have no faces");
}

std::expected<Spread, v3d::type::Failure> spreadOverQuadric(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width) {
    if (interpolation == scene::Interpolation::Constant || interpolation == scene::Interpolation::Uniform) {
        return constant(values, width);
    }
    return v3d::type::fail(std::string("a ") + scene::name(interpolation) + " primvar on a quadric, which moya does not yet read");
}

std::expected<Spread, v3d::type::Failure> spreadOverCurves(scene::Interpolation interpolation, const std::vector<float> & values, std::size_t width,
    const std::vector<std::uint32_t> & curves, std::size_t curveCount) {
    if (interpolation == scene::Interpolation::Constant) {
        return constant(values, width);
    }
    if (interpolation != scene::Interpolation::Uniform) {
        return v3d::type::fail(std::string("a ") + scene::name(interpolation) + " primvar on curves, which moya does not yet read");
    }
    if (const std::expected<void, v3d::type::Failure> fits = expect(values, width, curveCount, interpolation); !fits) {
        return std::unexpected(fits.error());
    }
    Spread out { .perPrimitive = 1, .values = {} };
    for (const std::uint32_t curve : curves) {
        append(out.values, values, width, curve);
    }
    return out;
}

};  // namespace v3d::moya::geometry::internal
