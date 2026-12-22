/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Settings.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/control/Workspaces.h>
#include <vertical3d/src/document/Document.h>

#include <expected>
#include <string>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::project {

/**
 * Which workspace the editor shows, and each project's own arrangement of it. The workspaces
 * themselves are kept by Workspaces. This shows one in the layout, records how the project
 * arranged it, and writes both to the settings.
 **/
class WorkspaceSwitcher final {
 public:
    /**
     * What the switcher reads and changes. The document is read when a command runs, so it
     * may be made after the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the layout of the editor's own window, which start() makes, and the windows it opened
        Places& places;
        // the project, whose own arrangement is kept
        const boost::shared_ptr<document::Document>& document;
        // asks which file a workspace is written to or read from
        const FileChoice& choice;
    };

    explicit WorkspaceSwitcher(const Parts& parts);

    /**
     * Register the commands that show, keep, reset, export and import the workspaces. Each one
     * gives the views their regions again after it runs.
     **/
    void registerCommands(CommandTable* table);

    /**
     * Read the workspaces the editor ships with and the ones the settings keep, make the layout,
     * and show the workspace the current project was last shown in, the one last shown, or the
     * first.
     *
     * @param shipped the workspace document the editor ships with, or nothing when it has none
     * @param settings the player's settings, which keep the workspaces. Without them the
     *        workspaces last only until the editor quits
     * @return nothing, or why no workspace could be shown
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> start(const boost::json::object* shipped,
        const boost::shared_ptr<v3d::engine::Settings>& settings = nullptr);

    /**
     * Show a workspace: the current project's own arrangement of it, or the workspace as it is
     * kept when the project has none.
     *
     * @return whether there is a workspace of that name that could be shown
     **/
    bool show(const std::string& name);

    /**
     * Record the current project's arrangement in the workspace shown, and save the settings.
     **/
    void record();

    /**
     * Show the workspace a project that was just opened or saved under a new name was last shown
     * in, or record the arrangement it has now when it has no record.
     **/
    void projectChanged();

    /**
     * @return the name of the workspace shown
     **/
    const std::string& shown() const noexcept;

    /**
     * @return the workspaces kept, which start() reads
     **/
    const boost::shared_ptr<control::Workspaces>& workspaces() const noexcept;

 private:
    /**
     * The name of a kept workspace.
     **/
    static std::string nameOf(const boost::json::object& workspace);

    /**
     * @return the workspace shown, as it is arranged: the editor's own window's layout, and under
     *         "windows" each window the editor opened, with its size and layout
     **/
    boost::json::object arranged() const;

    /**
     * Write the workspaces and the projects' records to the settings.
     **/
    void saveSettings();

    /**
     * Show the workspace a step after the one shown, wrapping at either end.
     **/
    void step(int step);

    /**
     * Show another workspace, and record the arrangement left behind and the one shown.
     * @return why it was refused: there is no window, or no such workspace
     **/
    Ran open(const std::string& name);

    /**
     * Write the workspace shown, as it is arranged, to a file the user chooses.
     **/
    void exportShown();

    /**
     * Keep the workspaces a file the user chooses holds, and show the first of them.
     **/
    void importChosen();

    /**
     * @return the current project's directory, as its record in the settings is keyed
     **/
    std::string projectKey() const;

    Parts parts_;
    boost::shared_ptr<v3d::engine::Settings> settings_;
    boost::shared_ptr<control::Workspaces> workspaces_;
    std::string shown_;
};

};  // namespace v3d::editor::app::project
