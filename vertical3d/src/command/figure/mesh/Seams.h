/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/figure/mesh/Seam.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <expected>
#include <string>
#include <vector>

#include <glm/mat3x3.hpp>

namespace v3d::editor::command::figure::mesh {

/**
 * What takes the points of one mesh to those of another, as both stood when they were bound. The
 * joints that both are bound to measure it.
 *
 * @return the matrix, or why there is none: no joint has both, or the joints put the meshes in
 *         different places. The reason follows the names of the two
 **/
[[nodiscard]] std::expected<glm::mat3, v3d::type::Failure> toSource(const scene::item::flat::Mesh& mesh, const scene::item::flat::Mesh& source);

/**
 * Give the points that the welds of a mesh hold the weights of the nearest places on its sources.
 *
 * Groups are matched by the joints they follow. The mesh is bound to a joint of a source that
 * weighs such a point, as it stood at the source's bind. It gets a weight group of its own for it.
 * A held point leaves the groups of the joints the source does not have. It
 * keeps its weights in the groups that follow no joint.
 *
 * @param setup the setup the sources are in, whose own welds are applied
 * @param mesh the mesh, which receives a copy of its geometry when a weight changes
 * @return what each weld holds, in their order, or why no weight could be taken
 **/
[[nodiscard]] std::expected<std::vector<Seam>, v3d::type::Failure> sew(const scene::item::flat::Setup& setup, scene::item::flat::Mesh* mesh);

/**
 * Apply the welds of every mesh that a change reaches, the sources first. A mesh whose points,
 * weights, binds and welds are as they were, and whose sources' are, is left alone.
 *
 * @param before what the figure held before the change
 * @param setup what it holds after it, which Setup::check() takes
 * @return the sentences to follow what the change did. They count the joints a mesh was bound to
 *         for its weld, and name a weld that holds no point any more
 **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> applyWelds(const scene::item::flat::Setup& before, scene::item::flat::Setup* setup);

/**
 * The points of an attachment that a command may weigh, which are those no weld holds.
 *
 * @param setup the setup the attachment is in
 * @param points the points the command was given
 * @return those points without the held ones, or a refusal that names the source when a weld holds
 *         every one of them
 **/
[[nodiscard]] std::expected<Freed, v3d::type::Failure> freeOf(const scene::item::flat::Setup& setup, const scene::item::flat::Attachment& attachment,
    const std::vector<v3d::brep::Index>& points);

/**
 * An attachment by its name and its slot's.
 **/
std::string inSlot(const scene::item::flat::Setup& setup, const scene::item::flat::Attachment& attachment);

/**
 * The longest side of the box round the points of a mesh.
 **/
float longestSide(const scene::item::flat::Mesh& mesh);

};  // namespace v3d::editor::command::figure::mesh
