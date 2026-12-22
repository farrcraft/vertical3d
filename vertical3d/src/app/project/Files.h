/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/app/project/WorkspaceSwitcher.h>
#include <vertical3d/src/script/Arguments.h>

#include <functional>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::project {

/**
 * The project's files: opening a project, saving it under a new name, importing a scene into
 * it and exporting it as glTF, USD or RIB, and reading a texture set into a material. It also asks
 * before unsaved changes are lost, and offers to recover an autosave. The platform's file
 * dialog and the prompt carry out the asking.
 **/
class Files final {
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
        // asks which file a command reads or writes
        const FileChoice& choice;
        const boost::shared_ptr<v3d::ui::shell::Prompt>& prompt;
    };

    /**
     * @param workspaces records the arrangement left behind, and shows a project's own
     **/
    Files(const Parts& parts, WorkspaceSwitcher* workspaces);

    /**
     * Register the project's commands, and the prompt's.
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

    /**
     * @return the images a texture can be chosen from
     **/
    static v3d::ui::shell::FileDialog::Filter images();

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
     * Read a project over the document, and show its workspace.
     **/
    void read(const boost::filesystem::path& manifest) const;

    /**
     * Choose a file to import into the document, of the kind one format is read from.
     **/
    void importScene(const v3d::ui::shell::FileDialog::Filter& kind) const;

    /**
     * Choose one image of a texture set, and read the set into a new material. The selected mesh
     * items wear it on every face.
     **/
    void importTextures() const;

    /**
     * Import the file a script names, as Import does a file chosen. A relative file is in the
     * project's directory.
     * @return nothing, or why nothing was imported: no file is named, or it cannot be read
     **/
    [[nodiscard]] Ran importNamed(script::Arguments* arguments) const;

    /**
     * Choose a file to export the scene to, of the kind one format is written as. A name
     * typed with none of its extensions is given the first.
     **/
    void exportScene(const v3d::ui::shell::FileDialog::Filter& kind) const;

    /**
     * Export the scene to the file a script names, as Export does a file chosen. A relative file
     * is in the project's directory.
     * @return nothing, or why nothing was written: no file is named, its format is not one the
     *         editor writes, or it cannot be written
     **/
    [[nodiscard]] Ran exportNamed(script::Arguments* arguments) const;

    /**
     * Write the scene to a file, as glTF, USD or RIB by its extension.
     **/
    [[nodiscard]] Ran exportTo(const boost::filesystem::path& file) const;

    /**
     * Write the scene as RIB, with the picture rendering it writes named beside it. It is seen
     * from the active view's shot. With no active view it is seen from the one selected scene
     * camera, else the first scene camera, and with neither it is refused.
     **/
    [[nodiscard]] Ran exportRib(const boost::filesystem::path& file) const;

    Parts parts_;
    WorkspaceSwitcher* workspaces_;
};

};  // namespace v3d::editor::app::project
