/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "BRep.h"

#include <boost/shared_ptr.hpp>

namespace v3d::brep {

/**
 * Polygon primitives, each one unit across and centred on the origin, so a mesh is placed by
 * its transform, not by where its geometry was built.
 *
 * The cylinder and the cone are open: neither has cap faces.
 *
 * Each has a uv attribute on its corners, laid out as Blender lays out its own primitives, and
 * every face flat. Each face's texture coordinates run the way its loop does, so a texture is not
 * mirrored seen from outside. The cube unfolds into a cross of quarter-unit squares. The plane
 * covers the unit square. The cylinder's side is a strip across the top half of the square,
 * leaving the bottom half where Blender puts its caps. The cone's side is a disc in the top
 * left quarter, beside where Blender puts its base.
 **/
boost::shared_ptr<BRep> cube();
boost::shared_ptr<BRep> plane();
boost::shared_ptr<BRep> cylinder();
boost::shared_ptr<BRep> cone();

};  // namespace v3d::brep
