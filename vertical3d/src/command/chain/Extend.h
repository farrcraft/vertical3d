/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include "Made.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::chain {

/**
 * Add a joint to the end of a chain, or begin one, as a tool that draws a chain does.
 *
 * The new joint is of the kind of the one above it, and 2D beneath a figure. It is turned as the
 * joint above it is, and its bone has no length until another joint is added to it. A joint that
 * had none beneath it is turned so that its bone runs to the new one, and is as long as the
 * distance. No joint that was there moves, and whatever follows one stays as it is.
 *
 * @param above the joint or the figure the new one goes beneath, or an empty pointer to begin a
 *        chain
 * @param place where the joint is to stand in the world. A 2D joint takes the part of it in its
 *        figure's plane
 **/
[[nodiscard]] Made extend(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& above, const glm::vec3& place);

};  // namespace v3d::editor::command::chain
