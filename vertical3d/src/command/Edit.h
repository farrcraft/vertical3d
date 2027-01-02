/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>

#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * An edit of items' own values, as the properties editor or a script sets them. They are a name, a
 * placement, a camera's lens, a light's emission, the numbers of a mesh's deformers and of the
 * item's constraints, a lattice's points and a curve item's style. A joint of either kind has its
 * rest. A 3D joint has its axis, and a 2D joint its inheritance and rig name.
 *
 * The edit is made as it happens, as a drag of a number moves it, so by the time the command is
 * made the change is done. The command records each item's values at both ends of the edit, and
 * undo and redo write either end back whole.
 **/
class Edit final : public Command {
 public:
    /**
     * What an edit can change of an item. A kind that has no lens, emission, style or axis keeps
     * that one at its default, and it is not written.
     **/
    struct Values {
        std::string name;
        scene::Pose pose;
        scene::item::Curve::Style style;
        std::string givenName{};     /**< a 2D joint's name for its rig, or empty for none **/
        scene::item::Joint::Axis axis = scene::item::Joint::Axis::X;     /**< the way a 3D joint's bone runs **/
    };

    /**
     * One item an edit changed, and its values at both ends of the edit.
     **/
    struct Change {
        boost::shared_ptr<scene::item::Item> item;
        Values before;
        Values after;
    };

    /**
     * @return the item's own values
     **/
    static Values of(const scene::item::Item& item);

    /**
     * Write values into an item: the name, the placement and the numbers of its constraints, and
     * the lens, emission, deformers' numbers, points, rest, axis or style its kind has.
     **/
    static void apply(scene::item::Item* item, const Values& values);

    /**
     * @return whether two sets of values are the same, within the tolerance a placement is
     *         compared at
     **/
    static bool same(const Values& first, const Values& second);

    /**
     * @param before the item's values when the edit began. What they became is read from the
     *        item now
     * @param what what to call the change, such as "rename"
     **/
    Edit(const boost::shared_ptr<scene::item::Item>& item, const Values& before, const std::string& what);

    /**
     * @param changes each item the edit changed, already changed
     * @param what what to call the change, such as "set lens.fov"
     **/
    Edit(const std::vector<Change>& changes, const std::string& what);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    std::vector<Change> changes_;
    std::string what_;
};

};  // namespace v3d::editor::command
