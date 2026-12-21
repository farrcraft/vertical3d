/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/material/internal/Network.h>
#include <MaterialXCore/Node.h>

namespace v3d::moya::material::internal {

/**
 * A surface node of Standard Surface, UsdPreviewSurface, glTF PBR or an RI surface translated onto
 * OpenPBR Surface, or the node as it was for any other definition. An RI surface's definition is
 * ND_ri_<shader>_surfaceshader, and its translation ND_ri_<shader>_to_open_pbr_surface.
 *
 * The api's MaterialX library translates each, as material::materialx::translated() says. It holds
 * the translations of Standard Surface, UsdPreviewSurface and glTF PBR, and material::Library reads
 * moya's own of RI's surfaces. A translation missing from the libraries is reported, and the node
 * is left as it was.
 **/
MaterialX::NodePtr translated(Network & network, const MaterialX::NodePtr & surface);

};  // namespace v3d::moya::material::internal
