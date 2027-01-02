/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lengths.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>

#include <variant>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::internal {

namespace {

void scalePoints(std::vector<glm::vec3>* points, float factor) {
    for (glm::vec3& point : *points) {
        point *= factor;
    }
}

};  // namespace

void scaleCurve(v3d::curve::Curve* curve, float factor) {
    if (auto* poly = std::get_if<v3d::curve::Poly>(&curve->shape)) {
        scalePoints(&poly->points, factor);
    } else if (auto* bezier = std::get_if<v3d::curve::Bezier>(&curve->shape)) {
        for (v3d::curve::BezierPoint& point : bezier->points) {
            point.position *= factor;
            point.left *= factor;
            point.right *= factor;
        }
    } else if (auto* smooth = std::get_if<v3d::curve::CatmullRom>(&curve->shape)) {
        scalePoints(&smooth->points, factor);
    } else if (auto* nurbs = std::get_if<v3d::curve::Nurbs>(&curve->shape)) {
        scalePoints(&nurbs->points, factor);
    }
}

};  // namespace v3d::interchange::internal
