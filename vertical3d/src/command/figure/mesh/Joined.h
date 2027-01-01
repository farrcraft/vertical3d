/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Setup.h>

#include <cstdint>
#include <vector>

#include "Seam.h"

#include <glm/mat3x3.hpp>

/*
 * The meshes of a figure that welds make one.
 */
namespace v3d::editor::command::figure::mesh {

/**
 * One of the meshes that welds hold together.
 **/
struct Joined final {
    std::int64_t attachment = 0;    /**< the id of the mesh **/
    glm::mat3 to{ 1.0F };           /**< takes its points to those of the mesh the others were asked for **/
    std::vector<Seam> seams{};      /**< what its own welds hold **/
};

/**
 * The meshes that welds hold to one: those it is welded to, those that are welded to it, and those
 * reached through them. A weld that holds no point joins nothing.
 *
 * @param mesh the id of an attachment of the setup, which is a mesh
 * @return the meshes in the setup's order, with the one asked for among them
 **/
std::vector<Joined> joined(const scene::item::flat::Setup& setup, std::int64_t mesh);

/**
 * The same with the welds that hold no point, whose meshes may be bound at two poses.
 * @return the meshes' ids, in the setup's order
 **/
std::vector<std::int64_t> welded(const scene::item::flat::Setup& setup, std::int64_t mesh);

};  // namespace v3d::editor::command::figure::mesh
