/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CommandSet.h"

#include <vertical3d/src/app/AreaCommands.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/BlendCommands.h>
#include <vertical3d/src/app/deform/DeformerCommands.h>
#include <vertical3d/src/app/deform/SkinCommands.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/MaterialCommands.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/PlaybackCommands.h>
#include <vertical3d/src/app/project/Files.h>
#include <vertical3d/src/app/RenderCommands.h>
#include <vertical3d/src/app/rig/FigureCommands.h>
#include <vertical3d/src/app/rig/ImageCommands.h>
#include <vertical3d/src/app/rig/JointCommands.h>
#include <vertical3d/src/app/rig/WeightCommands.h>
#include <vertical3d/src/app/ToolCommands.h>
#include <vertical3d/src/app/ViewCommands.h>
#include <vertical3d/src/app/project/WorkspaceSwitcher.h>

namespace v3d::editor::app {

/**
 **/
CommandSet::CommandSet(const Parts& parts) :
edits_({ .reporter = parts.reporter, .places = parts.places, .tools = parts.tools, .document = parts.document, .keys = parts.keys,
    .curveKey = parts.curveKey, .settings = parts.settings }),
materials_({ .reporter = parts.reporter, .tools = parts.tools, .document = parts.document }),
deformers_({ .reporter = parts.reporter, .document = parts.document }),
skins_({ .reporter = parts.reporter, .document = parts.document }),
blends_({ .reporter = parts.reporter, .document = parts.document }),
lattices_({ .reporter = parts.reporter, .document = parts.document }),
wraps_({ .reporter = parts.reporter, .document = parts.document }),
constraints_({ .reporter = parts.reporter, .document = parts.document }),
joints_({ .reporter = parts.reporter, .document = parts.document }),
chains_({ .reporter = parts.reporter, .tools = parts.tools, .document = parts.document }),
weights_({ .reporter = parts.reporter, .tools = parts.tools, .document = parts.document }),
brush_({ .reporter = parts.reporter, .tools = parts.tools, .document = parts.document }),
tools_({ .tools = parts.tools, .pointer = parts.places.pointer }),
views_({ .reporter = parts.reporter, .places = parts.places, .profiles = parts.profiles, .document = parts.document, .tools = parts.tools }),
areas_(parts.places),
choice_({ .reporter = parts.reporter, .dialog = parts.dialog, .prompt = parts.prompt }),
figures_({ .reporter = parts.reporter, .document = parts.document, .slots = parts.tools.slots, .choice = choice_ }),
meshes_({ .reporter = parts.reporter, .document = parts.document, .tools = parts.tools }),
outlines_({ .reporter = parts.reporter, .document = parts.document, .slots = parts.tools.slots }),
figureSkins_({ .reporter = parts.reporter, .document = parts.document, .slots = parts.tools.slots }),
orders_({ .reporter = parts.reporter, .document = parts.document, .slots = parts.tools.slots }),
images_({ .reporter = parts.reporter, .document = parts.document, .slots = parts.tools.slots }),
workspaces_({ .reporter = parts.reporter, .places = parts.places, .document = parts.document, .choice = choice_ }),
files_({ .reporter = parts.reporter, .places = parts.places, .document = parts.document, .tools = parts.tools, .choice = choice_, .prompt = parts.prompt },
    &workspaces_),
playback_({ .reporter = parts.reporter, .document = parts.document, .playback = parts.playback }),
render_({ .reporter = parts.reporter, .places = parts.places, .document = parts.document, .view = parts.renderView, .batch = parts.batch,
    .settings = parts.settings }) {
}

/**
 **/
void CommandSet::registerCommands(CommandTable* table) {
    edits_.registerCommands(table);
    materials_.registerCommands(table);
    deformers_.registerCommands(table);
    skins_.registerCommands(table);
    blends_.registerCommands(table);
    lattices_.registerCommands(table);
    wraps_.registerCommands(table);
    constraints_.registerCommands(table);
    joints_.registerCommands(table);
    chains_.registerCommands(table);
    weights_.registerCommands(table);
    brush_.registerCommands(table);
    figures_.registerCommands(table);
    meshes_.registerCommands(table);
    outlines_.registerCommands(table);
    figureSkins_.registerCommands(table);
    orders_.registerCommands(table);
    images_.registerCommands(table);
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
project::WorkspaceSwitcher& CommandSet::workspaces() noexcept {
    return workspaces_;
}

/**
 **/
const project::WorkspaceSwitcher& CommandSet::workspaces() const noexcept {
    return workspaces_;
}

/**
 **/
const project::Files& CommandSet::files() const noexcept {
    return files_;
}

/**
 **/
const project::FileChoice& CommandSet::choice() const noexcept {
    return choice_;
}

};  // namespace v3d::editor::app
