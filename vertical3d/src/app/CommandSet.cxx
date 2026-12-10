/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CommandSet.h"

#include <vertical3d/src/app/AreaCommands.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/PlaybackCommands.h>
#include <vertical3d/src/app/ProjectFiles.h>
#include <vertical3d/src/app/RenderCommands.h>
#include <vertical3d/src/app/ToolCommands.h>
#include <vertical3d/src/app/ViewCommands.h>
#include <vertical3d/src/app/WorkspaceSwitcher.h>

namespace v3d::editor::app {

/**
 **/
CommandSet::CommandSet(const Parts& parts) :
edits_({ .reporter = parts.reporter, .places = parts.places, .tools = parts.tools, .document = parts.document, .keys = parts.keys,
    .curveKey = parts.curveKey, .settings = parts.settings }),
tools_({ .tools = parts.tools, .pointer = parts.places.pointer }),
views_({ .reporter = parts.reporter, .places = parts.places, .profiles = parts.profiles }),
areas_(parts.places),
workspaces_({ .reporter = parts.reporter, .places = parts.places, .document = parts.document, .chooser = parts.chooser }),
files_({ .reporter = parts.reporter, .places = parts.places, .document = parts.document, .transform = parts.tools.transform, .chooser = parts.chooser, .prompt = parts.prompt },
    &workspaces_),
playback_({ .reporter = parts.reporter, .document = parts.document, .playback = parts.playback }),
render_({ .reporter = parts.reporter, .places = parts.places, .document = parts.document, .view = parts.renderView, .batch = parts.batch,
    .settings = parts.settings }) {
}

/**
 **/
void CommandSet::registerCommands(CommandTable* table) {
    edits_.registerCommands(table);
    tools_.registerCommands(table);
    views_.registerCommands(table);
    areas_.registerCommands(table);
    workspaces_.registerCommands(table);
    files_.registerCommands(table);
    playback_.registerCommands(table);
    render_.registerCommands(table);
}

/**
 **/
const EditCommands& CommandSet::edits() const noexcept {
    return edits_;
}

/**
 **/
const RenderCommands& CommandSet::renders() const noexcept {
    return render_;
}

/**
 **/
WorkspaceSwitcher& CommandSet::workspaces() noexcept {
    return workspaces_;
}

/**
 **/
const WorkspaceSwitcher& CommandSet::workspaces() const noexcept {
    return workspaces_;
}

/**
 **/
const ProjectFiles& CommandSet::files() const noexcept {
    return files_;
}

};  // namespace v3d::editor::app
