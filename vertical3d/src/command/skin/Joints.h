/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <vector>

#include <boost/shared_ptr.hpp>

/*
 * The joints a skin follows, and those it can.
 */
namespace v3d::editor::command::skin {

/**
 * The joints of the scene a skin follows, each once, in the order of its binds.
 **/
std::vector<boost::shared_ptr<scene::item::Joint>> followed(const scene::Scene& scene, const scene::deform::Skinning& skinning);

/**
 * The joints with no joint of their kind above them, in the scene's order. Each is the root of a
 * skeleton.
 **/
std::vector<boost::shared_ptr<scene::item::Joint>> roots(const scene::Scene& scene);

/**
 * A joint and every joint beneath it, each after those above it.
 **/
std::vector<boost::shared_ptr<scene::item::Joint>> skeleton(const scene::Scene& scene, const boost::shared_ptr<scene::item::Joint>& root);

};  // namespace v3d::editor::command::skin
