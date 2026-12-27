/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Path.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Binds.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <set>
#include <variant>
#include <vector>

namespace v3d::editor::scene::item::flat::outline {

/**
 **/
std::expected<void, v3d::type::Failure> Path::check() const {
    const auto* const bezier = std::get_if<v3d::curve::Bezier>(&curve.shape);
    if (bezier == nullptr) {
        return v3d::type::fail("is not a Bezier curve");
    }
    if (const auto drawn = v3d::curve::validate(curve); !drawn) {
        return v3d::type::fail("has a curve that cannot be drawn: " + drawn.error().reason);
    }
    const auto flat = [](const v3d::curve::BezierPoint& each) { return each.position.z == 0.0F && each.left.z == 0.0F && each.right.z == 0.0F; };
    if (!std::ranges::all_of(bezier->points, flat)) {
        return v3d::type::fail("has a point that is not in the figure's plane");
    }
    std::set<std::int64_t> joints;
    for (const Bind& bind : binds) {
        if (!joints.insert(bind.joint).second) {
            return v3d::type::fail("is bound to a joint twice");
        }
        if (!placing(bind.matrix)) {
            return v3d::type::fail("is bound with a matrix that cannot be used");
        }
    }
    if (influences.empty() ? !binds.empty() : influences.size() != bezier->points.size() * CONTROLS) {
        return v3d::type::fail("has weights for another number of points than it has");
    }
    for (const std::vector<Influence>& control : influences) {
        joints.clear();
        for (const Influence& each : control) {
            if (!std::isfinite(each.weight) || each.weight < 0.0F || !joints.insert(each.joint).second) {
                return v3d::type::fail("has a weight that cannot be used");
            }
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::item::flat::outline
