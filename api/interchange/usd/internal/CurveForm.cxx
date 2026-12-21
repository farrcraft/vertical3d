/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CurveForm.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <pxr/usd/usdGeom/tokens.h>

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal {

std::vector<glm::vec3> CurveForm::pinned(const std::vector<glm::vec3>& points) {
    std::vector<glm::vec3> extended;
    extended.reserve(points.size() + 2);
    extended.push_back((2.0F * points.front()) - points[1]);
    extended.insert(extended.end(), points.begin(), points.end());
    extended.push_back((2.0F * points.back()) - points[points.size() - 2]);
    return extended;
}

v3d::curve::BezierPoint CurveForm::freePoint(const glm::vec3& position) {
    return { .position = position, .left = position, .right = position, .leftType = v3d::curve::Handle::Free,
        .rightType = v3d::curve::Handle::Free };
}

std::optional<v3d::curve::Curve> CurveForm::bezierOf(const std::vector<glm::vec3>& points, bool periodic) {
    const std::size_t count = points.size();
    if (periodic ? (count < BEZIER_STEP || count % BEZIER_STEP != 0) : (count < CUBIC_ORDER || (count - 1) % BEZIER_STEP != 0)) {
        return std::nullopt;
    }
    v3d::curve::Bezier bezier;
    for (std::size_t at = 0; at < count; at += BEZIER_STEP) {
        v3d::curve::BezierPoint point = freePoint(points[at]);
        if (at > 0 || periodic) {
            point.left = points[(at + count - 1) % count];
        }
        if (at + 1 < count) {
            point.right = points[at + 1];
        }
        bezier.points.push_back(point);
    }
    return v3d::curve::Curve{ .shape = bezier, .closed = periodic };
}

std::optional<v3d::curve::Curve> CurveForm::catmullRomOf(const std::vector<glm::vec3>& points) {
    constexpr float SIXTH = 1.0F / 6.0F;
    if (points.size() < CUBIC_ORDER) {
        return std::nullopt;
    }
    v3d::curve::Bezier bezier;
    for (std::size_t at = 1; at + 1 < points.size(); at++) {
        v3d::curve::BezierPoint point = freePoint(points[at]);
        if (at > 1) {
            point.left = points[at] - ((points[at + 1] - points[at - 1]) * SIXTH);
        }
        if (at + 2 < points.size()) {
            point.right = points[at] + ((points[at + 1] - points[at - 1]) * SIXTH);
        }
        bezier.points.push_back(point);
    }
    return v3d::curve::Curve{ .shape = bezier };
}

v3d::curve::Curve CurveForm::bsplineOf(const std::vector<glm::vec3>& points) {
    v3d::curve::Nurbs nurbs;
    nurbs.points = points;
    for (std::size_t knot = 0; knot < points.size() + CUBIC_ORDER; knot++) {
        nurbs.knots.push_back(static_cast<float>(knot));
    }
    return { .shape = nurbs };
}

std::optional<v3d::curve::Curve> CurveForm::curveOf(const std::vector<glm::vec3>& points) const {
    const bool periodic = wrap == pxr::UsdGeomTokens->periodic;
    const bool pin = wrap == pxr::UsdGeomTokens->pinned;
    if (points.size() < 2) {
        return std::nullopt;
    }
    if (type == pxr::UsdGeomTokens->linear) {
        return v3d::curve::Curve{ .shape = v3d::curve::Poly{ points }, .closed = periodic };
    }
    if (basis == pxr::UsdGeomTokens->bezier) {
        return bezierOf(points, periodic);
    }
    if (basis == pxr::UsdGeomTokens->catmullRom) {
        if (periodic) {
            return v3d::curve::Curve{ .shape = v3d::curve::CatmullRom{ points }, .closed = true };
        }
        return catmullRomOf(pin ? pinned(points) : points);
    }
    if (periodic) {
        v3d::curve::Nurbs nurbs;
        nurbs.points = points;
        return v3d::curve::Curve{ .shape = nurbs, .closed = true };
    }
    const std::vector<glm::vec3> spline = pin ? pinned(points) : points;
    if (spline.size() < CUBIC_ORDER) {
        return std::nullopt;
    }
    return bsplineOf(spline);
}

};  // namespace v3d::interchange::usd::internal
