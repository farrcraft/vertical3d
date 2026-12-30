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
 * The commands that move slots in the setup draw order of their figures: forward or backward by one
 * place, to the front, and to the back.
 *
 * Each acts on the slots named, each as its figure's name, a slash and its own. Left without any,
 * it acts on the chosen slots, or else on the one slot that any other command of a slot finds.
 **/
class OrderCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
        // the slots chosen in the panels and the views, which a command left without any acts on
        const boost::shared_ptr<selection::ChosenSlots>& slots;
    };

    explicit OrderCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    Parts parts_;
};

};  // namespace v3d::editor::app::rig
