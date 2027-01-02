/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <array>
#include <cstdint>
#include <vector>

#include <CDT.h>

namespace v3d::brep::flat::internal {

/**
 * What of a triangulation is inside the outlines.
 **/
struct Inside final {
    std::vector<std::array<Index, 3>> triangles;
    CDT::EdgeUSet edges;                /**< every side of the triangles **/
    std::vector<std::uint8_t> points;   /**< 1 for each point a triangle uses **/
};

};  // namespace v3d::brep::flat::internal
