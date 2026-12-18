/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Settings.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The Render menu's commands: a render of the shot, a stop, a batch of every frame, and the render
 * settings. A render shows a render view, in a window of its own when no area holds one. The
 * settings command shows their editor. A batch needs no view when the scene has a camera. With
 * no render view a render is refused, and with no areas the settings are. How many frames a batch
 * renders at once is the user's setting.
 **/
class RenderCommands final {
 public:
    /**
     * The user's setting of how many frames a batch renders at once.
     **/
    static constexpr const char* PROCESSES = "batch_processes";

    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the active view, which the shot is chosen from, and the areas a render view shows in
        const Places& places;
        const boost::shared_ptr<document::Document>& document;
        // the render view, which runs a render, or null with no window
        const boost::shared_ptr<control::RenderView>& view;
        // what renders a batch of frames, which is made with the document
        const boost::shared_ptr<render::Batch>& batch;
        // the user's settings, or null when there are none, as in a test
        const boost::shared_ptr<v3d::engine::Settings>& settings;
    };

    explicit RenderCommands(const Parts& parts);

    /**
     * Register every command.
     **/
    void registerCommands(CommandTable* table) const;

    /**
     * Give the batch the count of frames at once the user's settings hold. A count the settings
     * do not hold, or one below 1, leaves the batch's own.
     **/
    void restore() const;

 private:
    Parts parts_;
};

};  // namespace v3d::editor::app
