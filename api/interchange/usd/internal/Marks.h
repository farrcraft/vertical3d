/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string_view>

namespace v3d::interchange::usd::internal {

/**
 * The customData key that marks a stage's root as one the writer made to hold the scene. The
 * reader leaves out a root so marked, and reads its children as the roots.
 **/
constexpr std::string_view GENERATED = "vertical3d:generated";

/**
 * The key Blender marks the root it makes with, which the reader takes as it takes GENERATED. The
 * writer never writes it. Blender's importer drops a root that has the key, whatever its value,
 * and with it the turn to z up and the scale to metres that it gives only to a stage's top prim.
 **/
constexpr std::string_view BLENDER_GENERATED = "Blender:generated";

/**
 * The customData key of a prim that holds its parent's mesh, camera, light or curves. The
 * reader takes such a prim as part of its parent's node.
 **/
constexpr std::string_view HOLDS_PARENT = "vertical3d:holdsParent";

/**
 * The scope of a stage's materials, and of those a prototype refers to.
 **/
constexpr const char* MATERIALS = "mtl";

};  // namespace v3d::interchange::usd::internal
