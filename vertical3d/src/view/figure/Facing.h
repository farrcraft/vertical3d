/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/view/ViewPort.h>

#include "Posed.h"

namespace v3d::editor::view::figure {

/**
 * Whether a figure faces +z with its y up, as the Front view shows it.
 **/
bool facesFront(const Posed& posed);

/**
 * Look straight at a figure through an orthographic camera, with its y up and the whole of it in
 * the view. The view has to be a free one, and its region set.
 *
 * It is seen from the side its own +z points to. A figure scaled to nothing leaves the view as it
 * was.
 *
 * @return whether the view was turned
 **/
bool face(ViewPort* view, const Posed& posed);

};  // namespace v3d::editor::view::figure
