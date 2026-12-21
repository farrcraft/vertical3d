/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <pxr/base/tf/token.h>

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal {

/**
 * How a BasisCurves prim's points make its curves: linear or cubic, the cubic basis, and the
 * wrap.
 **/
class CurveForm {
 public:
    pxr::TfToken type;
    pxr::TfToken basis;
    pxr::TfToken wrap;

    /**
     * One curve of the prim, or nothing when the form makes no curve of its points.
     **/
    [[nodiscard]] std::optional<v3d::curve::Curve> curveOf(const std::vector<glm::vec3>& points) const;

 private:
    /**
     * The order of a cubic curve, and how far apart a cubic Bezier curve's points on the curve
     * are.
     **/
    static constexpr unsigned int CUBIC_ORDER = 4;
    static constexpr std::size_t BEZIER_STEP = 3;
    /**
     * Each end point reflected through its neighbour and added beyond the end. A uniform B-spline
     * or Catmull-Rom curve over the longer list starts and ends on the given end points. USD's
     * pinned wrap asks for that.
     **/
    static std::vector<glm::vec3> pinned(const std::vector<glm::vec3>& points);
    /**
     * A point a Bezier curve passes through, with free handles that start on it.
     **/
    static v3d::curve::BezierPoint freePoint(const glm::vec3& position);
    /**
     * A cubic Bezier curve from its basis curve points: a point on the curve, then its right
     * handle and the next point's left one, and so on. A periodic curve's last two handles lead
     * back to its first point.
     **/
    static std::optional<v3d::curve::Curve> bezierOf(const std::vector<glm::vec3>& points, bool periodic);
    /**
     * An open Catmull-Rom basis curve as the Bezier curve it is. It runs from its second point
     * to its second to last, and each segment's handles lie a sixth of the way from one of its
     * neighbours to the other.
     **/
    static std::optional<v3d::curve::Curve> catmullRomOf(const std::vector<glm::vec3>& points);
    /**
     * An open uniform cubic B-spline basis curve, as a NURBS curve over evenly spaced knots,
     * which is the same curve.
     **/
    static v3d::curve::Curve bsplineOf(const std::vector<glm::vec3>& points);
};

};  // namespace v3d::interchange::usd::internal
