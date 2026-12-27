/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>

namespace v3d::editor::scene {

/**
 * The figure an item is, or the one a 2D joint is a joint of. A 2D joint is in a figure when every
 * item between them is a 2D joint.
 *
 * @param item an item of the scene, or none
 * @return the figure, or an empty pointer for an item in none
 **/
boost::shared_ptr<item::flat::Figure> figureWith(const Scene& scene, const boost::shared_ptr<item::Item>& item);

/**
 * The slots that would lose a joint if an item went beneath another. They stand on the item, or on
 * a 2D joint beneath it, or have something bound to one of these. That joint would leave the figure
 * that holds them.
 *
 * @param item what is to move
 * @param parent what it is to go beneath, or none
 * @return the slots' names, in the draw order. There are none for an item that is not a joint of a
 *         figure, or that stays in its figure
 **/
std::vector<std::string> cutOff(const Scene& scene, const boost::shared_ptr<item::Item>& item, const boost::shared_ptr<item::Item>& parent);

/**
 * From the space of a 2D joint to its figure's, at the current frame.
 *
 * @param joint the joint's document id
 * @return the matrix, or one that changes nothing for a joint that is not in the scene
 **/
glm::mat3 standsAt(const Scene& scene, std::int64_t joint);

};  // namespace v3d::editor::scene
