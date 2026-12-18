/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ProjectFiles.h"

#include <api/type/Failure.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/WorkspaceSwitcher.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/view/Through.h>
#include <vertical3d/src/view/ViewPort.h>

#include <expected>
#include <functional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 **/
ProjectFiles::ProjectFiles(const Parts& parts, WorkspaceSwitcher* workspaces) :
    parts_(parts),
    workspaces_(workspaces) {
}

/**
 **/
void ProjectFiles::registerCommands(CommandTable* table) const {
    const Parts parts = parts_;
    table->press("project::load", [this]() { open(); });
    table->script("project::save", [this]() { return save(); });
    table->press("project::saveAs", [this]() { saveAs(); });
    table->press("project::chooser::pick", [parts]() { parts.chooser->pick(); });
    table->press("project::chooser::accept", [parts]() { parts.chooser->accept(); });
    table->press("project::chooser::cancel", [parts]() { parts.chooser->close(); });
    table->press("project::export::rib", [this]() { exportRib(); });
    table->press("project::import::gltf", [this]() { importScene({ ".gltf", ".glb" }); });
    table->press("project::import::usd", [this]() { importScene({ ".usd", ".usda", ".usdc", ".usdz" }); });
    // there is no file to fill when no script names one
    table->script("project::import_scene", { { "file", script::Type::Text } }, [this](script::Arguments* arguments) { return importNamed(arguments); });
    // the prompt's buttons, in the order its answers are given
    table->press("project::prompt::answer0", [parts]() { parts.prompt->answer(0); });
    table->press("project::prompt::answer1", [parts]() { parts.prompt->answer(1); });
    table->press("project::prompt::answer2", [parts]() { parts.prompt->answer(2); });
}

/**
 **/
void ProjectFiles::askBeforeDiscarding(const std::function<void()>& proceed) const {
    const Parts parts = parts_;
    if (!parts.document->dirty() || !parts.prompt) {
        proceed();
        return;
    }
    parts.prompt->open("Save the changes to " + parts.document->project()->directory().filename().string() + "?", {
        { "Save", [this, proceed]() {
            // a project that could not be written still has changes to lose
            if (save()) {
                proceed();
            }
        } },
        { "Discard", [parts, proceed]() {
            // the changes are thrown away, so an autosave of them is not offered again
            parts.document->discardRecovery();
            proceed();
        } },
        { "Cancel", {} }
    }, {});
}

/**
 **/
bool ProjectFiles::offerRecovery(const std::function<void()>& answered) const {
    const Parts parts = parts_;
    if (!parts.document->recoverable() || !parts.prompt) {
        return false;
    }
    const std::function<void()> after = answered ? answered : []() {};
    parts.prompt->open("Recover the unsaved changes to " + parts.document->project()->directory().filename().string() + "?", {
        { "Recover", [parts, after]() {
            parts.transform->cancel();
            if (const std::expected<void, v3d::type::Failure> recovered = parts.document->recover(); !recovered) {
                std::ignore = parts.reporter.refuse("The unsaved changes could not be recovered: " + recovered.error().describe());
            }
            after();
        } },
        { "Discard", [parts, after]() {
            parts.document->discardRecovery();
            after();
        } }
    }, after);
    return true;
}

/**
 **/
Ran ProjectFiles::save() const {
    const std::expected<void, v3d::type::Failure> saved = parts_.document->save();
    if (!saved) {
        return parts_.reporter.refuse("The project could not be saved: " + saved.error().describe());
    }
    return {};
}

/**
 **/
void ProjectFiles::open() const {
    askBeforeDiscarding([this]() {
        // a project is opened by its manifest
        parts_.chooser->open(v3d::ui::shell::FileChooser::Mode::Open, parts_.document->project()->directory().parent_path(), { ".json" },
            [this](const boost::filesystem::path& chosen) {
                // a gesture under way is holding the mesh it started on, which the read is
                // about to take out of the scene
                parts_.transform->cancel();
                workspaces_->record();
                if (const std::expected<void, v3d::type::Failure> opened = parts_.document->open(chosen); !opened) {
                    std::ignore = parts_.reporter.refuse("The project could not be opened: " + opened.error().describe());
                    return;
                }
                workspaces_->projectChanged();
                offerRecovery();
            });
    });
}

/**
 **/
void ProjectFiles::saveAs() const {
    // the name typed is the new project's directory, so no extension is added to it
    parts_.chooser->open(v3d::ui::shell::FileChooser::Mode::Save, parts_.document->project()->directory().parent_path(), {},
        [this](const boost::filesystem::path& chosen) {
            if (const std::expected<void, v3d::type::Failure> saved = parts_.document->saveAs(chosen); !saved) {
                std::ignore = parts_.reporter.refuse("The project could not be saved: " + saved.error().describe());
                return;
            }
            workspaces_->projectChanged();
        });
}

/**
 **/
void ProjectFiles::importScene(const std::vector<std::string>& extensions) const {
    const Parts parts = parts_;
    parts.chooser->open(v3d::ui::shell::FileChooser::Mode::Open, parts.document->project()->directory().parent_path(), extensions,
        [parts](const boost::filesystem::path& chosen) { std::ignore = parts.reporter.report(parts.document->importScene(chosen)); });
}

/**
 **/
Ran ProjectFiles::importNamed(script::Arguments* arguments) const {
    if (!arguments->has("file")) {
        return parts_.reporter.refuse("import: a file is named, a glTF file or a USD stage");
    }
    // a relative file is read from the project's directory, wherever the editor was started
    const boost::filesystem::path named(arguments->text("file", []() { return std::string(); }));
    const boost::filesystem::path file = named.is_absolute() ? named : parts_.document->project()->directory() / named;
    return parts_.reporter.report(parts_.document->importScene(file));
}

/**
 **/
void ProjectFiles::exportRib() const {
    const boost::shared_ptr<view::ViewPort> active = parts_.places.activeView();
    if (!active || !active->camera()) {
        std::ignore = parts_.reporter.refuse("a scene is exported at a view, and there is no active view");
        return;
    }
    // the export goes in the project's directory, and the picture is named beside it, so
    // rendering the file writes it there
    const boost::filesystem::path& directory = parts_.document->project()->directory();
    std::ignore = parts_.reporter.report(parts_.document->exportRib(directory / "export.rib", view::shot(*parts_.document->scene(), *active),
        (directory / "export.png").generic_string()));
}

};  // namespace v3d::editor::app
