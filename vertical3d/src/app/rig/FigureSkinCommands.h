/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The commands of a cut-out figure's skins: add, copy, name, order and remove one, choose the one
 * the figure wears, and change which regions and joints are in it.
 *
 * Each acts on the skin named, or on the one the figure shows. The figure is found as the other
 * commands of a figure find it.
 **/
class FigureSkinCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
        // the slots chosen in the outliner and the views, which a command left without one acts on
        const boost::shared_ptr<selection::ChosenSlots>& slots;
    };

    explicit FigureSkinCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Register the commands that change what is in a skin.
     **/
    void registerMembers(CommandTable* table) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
