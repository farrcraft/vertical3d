/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

namespace v3d::editor::render {

/**
 * Values a mesh gives its triangles: one for each point, where every corner at a point holds the
 * same value, or else one for each corner of each triangle, in the order of the indices.
 *
 * It is not nested in Triangles. Clang cannot use a nested class's default member initializer
 * before the enclosing class is complete, and Triangles holds it in a std::optional.
 **/
template <typename T>
struct Varying {
    std::vector<T> values;
    /** Whether there is a value for each corner rather than for each point. **/
    bool corners = false;

    bool operator==(const Varying& other) const = default;
};

};  // namespace v3d::editor::render
