/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::material::materialx::internal {

/**
 * The MaterialX document of the translations onto OpenPBR Surface of the surface shaders
 * MaterialX ships no translation of: UsdPreviewSurface and glTF PBR. Each is a node definition
 * named as MaterialX names its own, ND_<shader>_to_open_pbr_surface. Its inputs are the shader's,
 * with the shader's defaults, and its outputs are OpenPBR's inputs, each named with `_out` after
 * it. A node graph built from standard nodes implements each.
 *
 * UsdPreviewSurface's normal is in tangent space, and its graph reads it as a normal map. glTF
 * PBR's normals are in world space, and a translation passes them to OpenPBR's directly, as it
 * passes Standard Surface's.
 **/
const char* translationGraphs();

};  // namespace v3d::material::materialx::internal
