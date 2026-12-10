/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/app/WorkspaceSwitcher.h>
#include <vertical3d/src/script/Arguments.h>

#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The project's files: opening a project, saving it under a new name, importing a scene into
 * it, exporting it as RIB, and the questions asked before unsaved changes are lost or an
 * autosave is recovered. The file chooser and the prompt carry out the asking.
 **/
class ProjectFiles final {
 public:
    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the active view, which an export is seen from
        const Places& places;
        const boost::shared_ptr<document::Document>& document;
        // the gesture under way, which is cancelled before the document is replaced
        const boost::shared_ptr<tool::Transform>& transform;
        const boost::shared_ptr<v3d::ui::shell::FileChooser>& chooser;
        const boost::shared_ptr<v3d::ui::shell::Prompt>& prompt;
    };

    /**
     * @param workspaces records the arrangement left behind, and shows a project's own
     **/
    ProjectFiles(const Parts& parts, WorkspaceSwitcher* workspaces);

    /**
     * Register the project's commands, and the file chooser's and the prompt's.
     **/
    void registerCommands(CommandTable* table) const;

    /**
     * Run something that replaces the document, asking first when it has unsaved changes.
     * Saving and then continuing, or discarding them and continuing, both run it. A save that
     * fails stops it, and so does cancelling.
     **/
    void askBeforeDiscarding(const std::function<void()>& proceed) const;

    /**
     * Offer to recover the project's autosave, when it holds changes no save kept.
     * @param answered runs once the offer is answered, whichever way, or dismissed. It does not
     *        run when nothing is asked.
     * @return whether the offer was made
     **/
    bool offerRecovery(const std::function<void()>& answered = {}) const;

 private:
    /**
     * Write the document to its project. A save that fails is refused, so the user sees it and
     * a script that saved stops there.
     * @return nothing, or why the project was not written
     **/
    [[nodiscard]] Ran save() const;

    /**
     * Choose a project to read over the document, or a name to write it under.
     **/
    void open() const;
    void saveAs() const;

    /**
     * Choose a file to import into the document, of the extensions one format is read from.
     **/
    void importScene(const std::vector<std::string>& extensions) const;

    /**
     * Import the file a script names, as Import does a file chosen. A relative file is in the
     * project's directory.
     * @return nothing, or why nothing was imported: no file is named, or it cannot be read
     **/
    [[nodiscard]] Ran importNamed(script::Arguments* arguments) const;

    /**
     * Write the scene as RIB beside the executable, seen from the shot's camera.
     **/
    void exportRib() const;

    Parts parts_;
    WorkspaceSwitcher* workspaces_;
};

};  // namespace v3d::editor::app
