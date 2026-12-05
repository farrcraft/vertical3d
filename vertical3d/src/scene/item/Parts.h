/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include "Components.h"
#include "Item.h"

namespace v3d::editor::scene::item {

/**
 * @return whether the item has parts of a kind. A mesh has vertices, edges and faces. A curve
 *         has control points, which are its vertices, and has handles when one of its curves
 *         is a Bezier curve. No other item has parts.
 **/
bool hasKind(const Item& item, Component kind);

/**
 * @return whether the item has the part an index names. A vertex, edge or face of a mesh is
 *         there when its geometry has one of that index. A control point or a handle of a curve
 *         is there when CurvePoint's numbering reaches it, and a handle only on a Bezier curve.
 **/
bool holds(const Item& item, Component kind, v3d::brep::Index part);

};  // namespace v3d::editor::scene::item
