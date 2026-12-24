/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * An item of any kind put into the scene.
 *
 * The command holds the item rather than its id, so an item taken out of the scene by an
 * undo stays alive and comes back with the id it had. A transform command deeper in the
 * history names the same object, and would name nothing if the item had been rebuilt.
 *
 * A 2D joint whose name another joint of its figure has in the rig is given one of its own there.
 **/
class Create final : public Command {
 public:
    /**
     * @param kind what the item is called, which is the name the command reports
     * @param parent the item it goes beneath, or none
     **/
    Create(const boost::shared_ptr<scene::Scene>& scene,
        const boost::shared_ptr<scene::item::Item>& item,
        const std::string& kind, const boost::shared_ptr<scene::item::Item>& parent = {});

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<scene::item::Item> item_;
    std::string kind_;
    boost::shared_ptr<scene::item::Item> parent_;
};

};  // namespace v3d::editor::command
