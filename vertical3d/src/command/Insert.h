/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Several items put into the scene as one change, with their hierarchy and their curves, and with
 * the slots that stand on new joints of a figure already there.
 *
 * Removing an item takes its links and its curves with it, so the command holds both and puts them
 * back each time it is redone. A 2D joint whose name another joint of its figure has in the rig is
 * given one of its own there.
 **/
class Insert final : public Command {
 public:
    /**
     * One item, and what it goes beneath: an item of the scene, one earlier in the list, or none.
     **/
    struct Entry final {
        boost::shared_ptr<scene::item::Item> item;
        boost::shared_ptr<scene::item::Item> parent{};
        scene::Curves curves{};
    };

    /**
     * @param entries the items, which are in no scene, each after what it goes beneath
     * @param selection which of them become the selection
     * @param name what the command is called
     * @param figures each figure already in the scene that takes slots on the new joints
     **/
    Insert(const boost::shared_ptr<scene::Scene>& scene, const std::vector<Entry>& entries, const scene::Items& selection,
        const std::string& name, const std::vector<figure::Held>& figures = {});

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    boost::shared_ptr<scene::Scene> scene_;
    std::vector<Entry> entries_;
    scene::Items selection_;
    std::string name_;
    std::vector<figure::Held> figures_;
};

};  // namespace v3d::editor::command
