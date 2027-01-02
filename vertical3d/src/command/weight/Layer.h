/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::command::weight {

/**
 * What a stroke paints on the meshes of a Canvas: a group of the mesh that is painted. The joint it
 * follows finds the group that each mesh joined to it has in its place.
 **/
struct Layer final {
    std::string group;
    std::optional<scene::item::flat::Mesh::Bind> bind{};    /**< the joint, from the space of the mesh painted, or nothing for none **/
    std::vector<float> shares{};                            /**< the share of each point of the canvas **/
};

};  // namespace v3d::editor::command::weight
