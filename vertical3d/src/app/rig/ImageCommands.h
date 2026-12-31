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
 * The commands that change the record the scene keeps of an image file: its name, its path, its
 * pixels to a unit and its parts. One removes a record that no figure shows.
 *
 * Each acts on the image named, or on the scene's only one. A part's acts on the part named, or on
 * the image's only one. None changes a file.
 *
 * Three read a painted file again. Left without an image, they act on the one the selection shows,
 * or on the scene's only painted one.
 **/
class ImageCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
        // the slots chosen in the outliner and the views
        const boost::shared_ptr<selection::ChosenSlots>& slots;
    };

    explicit ImageCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Register the commands that read a painted file again.
     **/
    void registerPainted(CommandTable* table) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
