/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Named.h>

#include <optional>

namespace v3d::editor::command::figure::mesh {

/**
 * Weld a mesh to another of its figure, or change the distance of a weld it has. Each of its points
 * within the distance of the other takes the weights of the nearest place there, now and after each
 * later change to either mesh.
 *
 * The change counts the points the weld holds. It counts those with no partner as well, which are
 * on an edge the two share where only one of them has a point.
 *
 * It is refused for what is no mesh, for a linked mesh, and for a mesh welded to itself, directly
 * or through others. It is refused as well when the two are bound to no joint in common, when their
 * joints put them in different places, and when no point is within the distance.
 *
 * @param source the other mesh. A linked mesh stands for its source
 * @param distance in the space of the points, at least 0. Left out, a new weld has SHARE of the
 *        mesh's longest side and one that is there keeps its own
 **/
[[nodiscard]] Change::Made weld(const Change::Subject& subject, const Named& source, const std::optional<float>& distance);

/**
 * The distance of a new weld, as a share of the longest side of the mesh that takes the weights.
 **/
inline constexpr float SHARE = 0.01F;

/**
 * Take a weld away. The mesh keeps the weights it has. It is refused when there is no such weld.
 * @param source the other mesh, or nothing for every weld of the mesh
 **/
[[nodiscard]] Change::Made unweld(const Change::Subject& subject, const std::optional<Named>& source);

};  // namespace v3d::editor::command::figure::mesh
