/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <vector>

namespace v3d::editor::scene::exchange {

/**
 * The corners of a geometry in the order an interchange mesh has them, each a half edge that ends
 * at its point: one face after another, and each face counter-clockwise seen from outside.
 **/
std::vector<v3d::brep::Index> cornersOf(const v3d::brep::BRep& geometry);

};  // namespace v3d::editor::scene::exchange
