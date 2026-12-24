/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

using FlatJoints = std::vector<boost::shared_ptr<item::flat::Joint>>;

/**
 * A 2D joint given a name for its rig, and the one it was given before. Either is empty for none.
 **/
struct RigName final {
    /**
     * Joints that go into a figure, and those of it already there. One that is in both goes in.
     **/
    struct Meeting final {
        FlatJoints joining;
        FlatJoints there{};
    };

    boost::shared_ptr<item::flat::Joint> joint;
    std::string before;
    std::string after;
};

/**
 * An item, when it is a 2D joint, and every 2D joint beneath it through 2D joints alone.
 * @param item an item of the scene, or none for the 2D joints that are beneath nothing
 * @return the joints, each after its parent. For an item that is not a 2D joint they are those of
 *         the figures that lie in its space
 **/
FlatJoints flatJoints(const Scene& scene, const boost::shared_ptr<item::Item>& item);

/**
 * The joints of the figure a 2D joint would join beneath an item. They are those that lie in the
 * same space: the space of the nearest item above that is not a 2D joint, or the world's. No two of
 * them have the same rigName().
 * @param item an item of the scene, or none for no parent
 **/
FlatJoints figureOf(const Scene& scene, const boost::shared_ptr<item::Item>& item);

/**
 * The names joints take to go into a figure where theirs are taken, made as Scene::unused() makes
 * them. The first of the joining joints with a name that is free keeps it.
 * @return a name for each joint that has to take one, and nothing for the rest
 **/
std::vector<RigName> settle(const RigName::Meeting& meeting);

/**
 * The names the joints of a scene take so that no figure has two of one name, as a document that
 * was changed elsewhere can.
 **/
std::vector<RigName> settle(const Scene& scene);

};  // namespace v3d::editor::scene
