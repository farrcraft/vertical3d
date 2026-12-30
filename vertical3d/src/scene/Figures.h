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
 * Every figure of a scene, in the scene's order.
 **/
std::vector<boost::shared_ptr<item::flat::Figure>> figuresOf(const Scene& scene);

/**
 * The figure an item is, or the one a 2D joint is a joint of. A 2D joint is in a figure when every
 * item between them is a 2D joint.
 *
 * @param item an item of the scene, or none
 * @return the figure, or an empty pointer for an item in none
 **/
boost::shared_ptr<item::flat::Figure> figureWith(const Scene& scene, const boost::shared_ptr<item::Item>& item);

/**
 * What of a figure would lose a joint, by the names of its slots and of its skins.
 **/
struct CutOff final {
    std::vector<std::string> slots{};   /**< those with a part on the joint or bound to it, in the draw order **/
    std::vector<std::string> skins{};   /**< those that own it, in their order **/

    bool empty() const noexcept;
};

/**
 * What would lose a joint if an item went beneath another. The joint is the item, or a 2D joint
 * beneath it, and would leave the figure that holds the slot or the skin.
 *
 * @param item what is to move
 * @param parent what it is to go beneath, or none
 * @return nothing, for an item that is not a joint of a figure or that stays in its figure
 **/
CutOff cutOff(const Scene& scene, const boost::shared_ptr<item::Item>& item, const boost::shared_ptr<item::Item>& parent);

/**
 * From the space of a 2D joint to its figure's, at the current frame.
 *
 * @param joint the joint's document id
 * @return the matrix, or one that changes nothing for a joint that is not in the scene
 **/
glm::mat3 standsAt(const Scene& scene, std::int64_t joint);

};  // namespace v3d::editor::scene
