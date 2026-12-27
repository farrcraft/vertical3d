/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The changes to what a mesh item's skins follow, and to the weights that binding makes.
 **/
namespace v3d::editor::command::skin {

/**
 * A mesh item's deformers, before a change to what its skins follow and after it.
 **/
struct Held final {
    boost::shared_ptr<scene::item::Mesh> mesh;
    scene::deform::Stack before{};
    scene::deform::Stack after{};
};

/**
 * @param deformer the skin's name, or empty for the item's only one
 * @return a skin of a mesh item, which the item holds, or why there is none
 **/
[[nodiscard]] std::expected<const scene::deform::Deformer*, v3d::type::Failure> skinNamed(const scene::item::Mesh& mesh, const std::string& deformer);

/**
 * Change what one skin follows.
 **/
using Edit = std::function<void(scene::deform::Skinning* skinning)>;

/**
 * Work out a change to every skin of some mesh items, which leaves the items as they are.
 *
 * @return those of the items that it changes
 **/
std::vector<Held> edited(const scene::Meshes& meshes, const Edit& edit);

/**
 * Give a mesh item of the scene the deformers a command kept for it.
 *
 * @throws std::logic_error when the scene refuses them, since the command worked them out for the
 *         scene as it now stands
 **/
void give(scene::Scene* scene, const scene::item::Mesh& mesh, const scene::deform::Stack& deformers);

};  // namespace v3d::editor::command::skin
