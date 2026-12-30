/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include <glm/ext/quaternion_float.hpp>

namespace v3d::editor::command {

/**
 * One curve of an item, before and after its keys are given other values. An empty curve is no
 * curve.
 **/
struct Rekeyed final {
    std::string path;
    v3d::animation::Curve before;
    v3d::animation::Curve after;
};

/**
 * An item's three rotation curves with their keys given the angles of a rotation made from the one
 * the item shows.
 *
 * Every frame any of the three has a key on is keyed on all three. Each frame's angles are read
 * closest to the last frame's, so the curves do not jump a whole turn between keys. A key keeps its
 * interpolation and slopes, and an angle that had no curve takes one.
 *
 * @param order the order the angles are read in
 * @param turned what is put before the item's rotation at each frame, which is no turn to key the
 *        rotation it shows
 * @return the three curves, or none when the item has no rotation keys
 **/
std::vector<Rekeyed> rekeyedRotation(const scene::Scene& scene, const scene::item::Item& item, scene::item::Item::Order order,
    const glm::quat& turned);

};  // namespace v3d::editor::command
