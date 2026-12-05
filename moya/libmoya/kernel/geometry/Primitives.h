/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/primitive/Curves.h>
#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>
#include <moya/libmoya/kernel/geometry/primitive/ShapeHit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/primitive/Shear.h>
#include <moya/libmoya/kernel/geometry/primitive/Triangle.h>
#include <moya/libmoya/kernel/geometry/primitive/TriangleHit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Sampled.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::kernel::geometry {

/**
 * Every geometry's primitives, each in its geometry's own space, at each of its samples. A
 * traversal reads a primitive from here at a ray's time.
 **/
struct Primitives {
    /**
     * A geometry as a traversal holds it: the form of its primitives, and where their values are
     * held at each sample. Triangles read their points, three per triangle. Points read their
     * centres and their widths. A quadric reads its dimensions. Curves read their segments'
     * control points, and from ends whether each closes its curve.
     **/
    struct Held {
        primitive::Form form { primitive::Form::Triangles };
        Sampled points;
        Sampled widths;
        Sampled quadric;
        Sampled controls;
        std::uint32_t ends { 0 };
    };

    /** Three points per triangle, or a point's centre, at each sample. **/
    Array<glm::vec3> points;

    /** Every point's width, at each sample. **/
    Array<float> widths;

    /** Every quadric's dimensions, at each sample. **/
    Array<primitive::Quadric> quadrics;

    /** Every segment's control points, two or four to a segment, at each sample. **/
    Array<glm::vec4> controls;

    /** One for each segment that closes its curve, and zero for one the next carries on from. **/
    Array<std::uint32_t> ends;

    /** The times of the samples of everything that moves. **/
    Array<float> times;

    Array<Held> geometries;

    /**
     * Whether a ray meets the primitive at an index of a geometry within [start, end), as the
     * geometry stands at the ray's time, and where. A primitive is a triangle, a round or a flat
     * point, a quadric, or a segment of curves.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the geometry, then the index
    MOYA_KERNEL bool meets(const primitive::Shear & shear, std::uint32_t geometry, std::uint32_t index, const Ray & ray, float start, float end,
        primitive::ShapeHit & hit) const {
        const Held & held = geometries[geometry];
        switch (held.form) {
            case primitive::Form::Triangles: {
                primitive::TriangleHit triangle;
                if (!primitive::intersectTriangle(shear, sampleAt(held.points, points.data, times.data, index * 3U, ray.time),
                        sampleAt(held.points, points.data, times.data, (index * 3U) + 1U, ray.time),
                        sampleAt(held.points, points.data, times.data, (index * 3U) + 2U, ray.time), start, end, triangle)) {
                    return false;
                }
                hit.distance = triangle.distance;
                hit.uv = triangle.uv;
                return true;
            }
            case primitive::Form::RoundPoints:
            case primitive::Form::FlatPoints: {
                const glm::vec3 centre = sampleAt(held.points, points.data, times.data, index, ray.time);
                const float radius = 0.5F * sampleAt(held.widths, widths.data, times.data, index, ray.time);
                return held.form == primitive::Form::RoundPoints ? primitive::intersectSphere(centre, radius, ray, start, end, hit) :
                                                                   primitive::intersectFacing(centre, radius, ray, start, end, hit);
            }
            case primitive::Form::Quadric:
                return primitive::intersectQuadric(primitive::sampledQuadric(held.quadric, quadrics.data, times.data, ray.time), ray, start, end, hit);
            case primitive::Form::RoundLinearCurves:
            case primitive::Form::FlatLinearCurves:
            case primitive::Form::RoundCubicCurves:
            case primitive::Form::FlatCubicCurves: {
                const std::uint32_t count = primitive::controlsOf(held.form);
                glm::vec4 at[4];
                for (std::uint32_t control = 0; control < count; ++control) {
                    at[control] = sampleAt(held.controls, controls.data, times.data, (index * count) + control, ray.time);
                }
                const bool closes = ends[held.ends + index] != 0U;
                return primitive::intersectCurve(held.form, at, closes, ray, start, end, hit);
            }
        }
        return false;
    }
};

};  // namespace v3d::moya::kernel::geometry
