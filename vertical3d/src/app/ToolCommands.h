/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/control/chrome/Pointer.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The commands that choose what the tools do: the select mask, the camera move latched or held,
 * the transform tool's mode, and whether a click adds to the selection.
 **/
class ToolCommands final {
 public:
    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Tools& tools;
        // where the pointer is, which a held pan starts from
        const boost::shared_ptr<control::chrome::Pointer>& pointer;
    };

    explicit ToolCommands(const Parts& parts);

    /**
     * Register every command.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Choose the transform tool's mode, or the select mask the select tool picks under and the
     * transform tool's handles move.
     **/
    void transformMode(const std::string& name) const;
    void selectMask(const std::string& name) const;

    /**
     * Hold or release a camera move for as long as its modifier is down.
     **/
    void cameraMode(const std::string& name, bool pressed) const;

    Parts parts_;
};

};  // namespace v3d::editor::app
