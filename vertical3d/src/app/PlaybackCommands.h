/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/document/Document.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The timeline's playback commands: play and stop, a step either way, the first and last
 * frames, and the selection's keys. Playback carries each one out.
 **/
class PlaybackCommands final {
 public:
    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the selected items, whose keys are stepped between
        const boost::shared_ptr<document::Document>& document;
        const boost::shared_ptr<control::Playback>& playback;
    };

    explicit PlaybackCommands(const Parts& parts);

    /**
     * Register every command.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    Parts parts_;
};

};  // namespace v3d::editor::app
