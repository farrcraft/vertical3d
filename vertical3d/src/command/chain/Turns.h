/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <optional>

#include "Made.h"
#include "Stay.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::chain {

/**
 * Turn joints so that the axis of each runs along its bone, to the nearest joint beneath it. Each
 * is turned by the smallest angle that does.
 *
 * Of several joints beneath one, the axis runs to that nearest to the way it runs now. The bone's
 * length becomes the distance. A joint with none beneath it is turned the way of the joint above,
 * and keeps its length. A joint with neither is left alone. No joint moves, and whatever follows
 * one stays as it is.
 *
 * @param axis the axis the bones then run along, or nothing for each joint's own. Only a 3D joint
 *        has another than x
 **/
[[nodiscard]] Made orient(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const std::optional<scene::item::Joint::Axis>& axis);

/**
 * What turns a joint by the smallest angle so that its bone runs to a place, and is as long as the
 * distance. What is beneath the joint stays where it is.
 *
 * @param placed where the joint stands
 * @param place a place in the world, or for a 2D joint one in its figure's plane
 * @return the joint's move, or nothing when it stands at the place, or is scaled to nothing
 **/
std::optional<Stay::Move> reaching(const boost::shared_ptr<scene::item::Item>& joint, const scene::evaluation::Placed& placed, const glm::vec3& place);

/**
 * How far joints are moved and turned, in the world.
 **/
struct Offset final {
    glm::vec3 translation{ 0.0F };
    glm::vec3 rotation{ 0.0F };     /**< in degrees about the world's x, y and z in turn, at each joint's own origin **/
    bool beneath = false;           /**< whether what is beneath a joint goes along **/
};

/**
 * Move joints by their rests, with no change to what follows them. A 2D joint takes the part of the
 * offset that lies in its figure's plane.
 **/
[[nodiscard]] Made displace(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const Offset& offset);

};  // namespace v3d::editor::command::chain
