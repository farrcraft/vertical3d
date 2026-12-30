/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/geometry/Plane.h>

#include <string>

namespace v3d::editor::command::weight {

/**
 * Which weight group is mirrored, into which, and across what.
 **/
struct Mirroring final {
    std::string from;
    std::string to{};       /**< the group the points are given weights in, or empty for the opposite of from **/
    v3d::type::geometry::Plane plane;       /**< the mirror, in the geometry's own space **/
};

};  // namespace v3d::editor::command::weight
