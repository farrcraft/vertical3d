/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Curve.h>

#include "Spot.h"

namespace v3d::editor::scene::item::flat::outline {

/**
 * One handle of a path of a figure.
 **/
struct Grip final {
    Spot at;
    v3d::curve::Side side = v3d::curve::Side::Left;

    bool operator==(const Grip& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat::outline
