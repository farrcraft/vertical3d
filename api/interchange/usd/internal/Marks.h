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
 * The customData key of a prim that stands where a joint of a skeleton does, whose value is the
 * joint's name in the skeleton. The reader takes such a prim as part of the joint's node.
 **/
constexpr std::string_view JOINT = "vertical3d:joint";

/**
 * The relationship to the skeleton whose joint a prim marked JOINT is, and from a skeleton to
 * the one whose joints it binds at another pose. The reader gives the two one set of nodes.
 **/
constexpr std::string_view SKELETON = "vertical3d:skeleton";

/**
 * The customData key of a skeleton that lists the joints that are there only for the points of a
 * mesh that follow no joint, which UsdSkel would put at the skeleton's origin. The reader leaves
 * them out.
 **/
constexpr std::string_view STANDS = "vertical3d:stands";

/**
 * The customData key of a blend shape that gives its name, when its animation plays it by
 * another. An animation plays every mesh of a skeleton, so each of its weights has a name of its
 * own.
 **/
constexpr std::string_view TARGET = "vertical3d:target";

/**
 * The scope of a stage's materials, and of those a prototype refers to.
 **/
constexpr const char* MATERIALS = "mtl";

};  // namespace v3d::interchange::usd::internal
