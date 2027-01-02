/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include "Command.h"
#include "Placement.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Items gathered beneath a new group, which becomes the selection.
 *
 * The group is placed at the mean of the items' origins, with no rotation and no scale. It
 * goes beneath the items' parent when they all have the same one, and has no parent
 * otherwise. Each item's placement is changed so that it stays where it was in the world.
 * That is exact for an item that keeps its parent's space. An item moved out from under a
 * sheared parent loses the shear, because a placement cannot hold one. A joint keeps its placement
 * and takes a rest instead, as movedUnder() says.
 *
 * A 2D joint in the group lies in the plane at z = 0 of the group, so a group of items of one
 * parent with a 2D joint among them is placed on that plane. The joint is then in no figure, so
 * nothing is grouped when a slot stands on one of the joints. Nor is anything when an item leaves
 * its place in a chain that a constraint bends, as scene::Scene::parentable() says.
 *
 * Everything is worked out when the command is made, from the scene as it stands then, and
 * redo() and undo() only apply it.
 **/
class Group final : public Command {
 public:
    /**
     * @param items what to group. An item beneath another of them is left where it is, and
     *        moves with the other
     **/
    Group(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return the group the items go beneath
     **/
    const boost::shared_ptr<scene::item::Group>& group() const noexcept;

    /**
     * @return whether nothing is grouped. The command then does nothing
     **/
    bool empty() const noexcept;

    /**
     * @return why a constraint does not allow the group, or nothing when none stops it
     **/
    const std::string& refused() const noexcept;

 private:
    /** One item grouped, its parent before, and where it stands before and after. **/
    struct Member {
        boost::shared_ptr<scene::item::Item> item;
        boost::shared_ptr<scene::item::Item> parent;
        Stand before;
        Stand after;
    };

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<scene::item::Group> group_;
    // the group's own parent, or empty when it has none
    boost::shared_ptr<scene::item::Item> parent_;
    std::vector<Member> members_;
    std::string refused_;
};

};  // namespace v3d::editor::command
