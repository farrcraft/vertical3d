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
 * The commands of what a slot shows that has no image. They add a clip, a bounding box, a point or
 * a path to a slot, give one other points, and change where a clip ends and how a path runs.
 *
 * Each finds the slot or the region it acts on as the other commands of a figure do.
 **/
class OutlineCommands final {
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

    explicit OutlineCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    void registerSlots(CommandTable* table) const;
    void registerRegions(CommandTable* table) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
