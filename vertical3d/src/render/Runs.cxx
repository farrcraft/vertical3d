/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Runs.h"

#include <api/curve/Basis.h>
#include <api/curve/Curves.h>

#include <cstddef>
#include <utility>
#include <vector>

namespace v3d::editor::render {

namespace {

/** The Bezier segments each span of a weighted NURBS curve, or one above cubic, is cut into. **/
constexpr unsigned int kPieces = 4;

};  // namespace

std::vector<std::vector<v3d::curve::BasisCurve>> runs(const v3d::curve::Curves& curves) {
    std::vector<std::vector<v3d::curve::BasisCurve>> made;
    for (std::size_t index = 0; index < curves.size(); index++) {
        v3d::curve::BasisCurve converted = v3d::curve::toBasis(curves.curve(index), kPieces);
        if (made.empty() || made.back().front().basis != converted.basis || made.back().front().periodic != converted.periodic) {
            made.emplace_back();
        }
        made.back().push_back(std::move(converted));
    }
    return made;
}

};  // namespace v3d::editor::render
