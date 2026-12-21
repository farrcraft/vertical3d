/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string_view>

namespace v3d::interchange::usd::internal {

/**
 * The customData key that marks a stage's root as one an exporter made to hold the scene. The
 * reader leaves out a root so marked, and reads its children as the roots. Blender writes it
 * and its importer reads it, so the writer writes it too.
 **/
constexpr std::string_view GENERATED = "Blender:generated";

/**
 * The customData key of a prim that holds its parent's mesh, camera, light or curves. The
 * reader takes such a prim as part of its parent's node.
 **/
constexpr std::string_view HOLDS_PARENT = "vertical3d:holdsParent";

/**
 * The customData key of the scope that holds the surface the writer binds to every mesh, since
 * the scene holds no materials. The reader leaves out a scope so marked, and notes nothing.
 **/
constexpr std::string_view SURFACE = "vertical3d:surface";

};  // namespace v3d::interchange::usd::internal
