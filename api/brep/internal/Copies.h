/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Triangulation.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "Carried.h"

namespace v3d::brep::internal {

/**
 * The triangles being made, and the copies made of each vertex so far, each with what it
 * carries and its index among the triangles' vertices. withUvs and withColors say whether the
 * triangles hold texture coordinates and colours.
 **/
struct Copies {
    bool withUvs = false;
    bool withColors = false;
    std::vector<std::vector<std::pair<Carried, std::uint32_t>>> made;
    Triangles result;
};

};  // namespace v3d::brep::internal
