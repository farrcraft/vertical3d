/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/selection/ChosenKeys.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The commands that change the document: making items, grouping them, keying them, auto key,
 * giving meshes geometry of their own, giving items a rotation order, placing items by value, the
 * modelling operations and undo. Each one reports what the document said.
 **/
class EditCommands final {
 public:
    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the active view, which a camera or a light is made at when a script does not say where
        const Places& places;
        // the select mask, which a modelling operation needs
        const Tools& tools;
        const boost::shared_ptr<document::Document>& document;
        // the keys chosen in the timeline, which Delete Keys deletes
        const boost::shared_ptr<selection::ChosenKeys>& keys;
    };

    explicit EditCommands(const Parts& parts);

    /**
     * Register every command. A key binding in mappings.json and a menu item in the ui config
     * invoke a command by these names, so all three spell them the same way.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    /**
     * The commands that make an item: the primitives, the cameras, the lights, the curves and
     * a group.
     **/
    void registerCreate(CommandTable* table) const;

    /**
     * The modelling operations, each under the select mask whose parts it works on.
     **/
    void registerModelling(CommandTable* table) const;

    Parts parts_;
};

};  // namespace v3d::editor::app
