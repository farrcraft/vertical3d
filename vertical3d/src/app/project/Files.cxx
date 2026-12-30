/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Files.h"

#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/project/WorkspaceSwitcher.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/view/Through.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cctype>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::project {

/**
 **/
Files::Files(const Parts& parts, WorkspaceSwitcher* workspaces) :
    parts_(parts),
    workspaces_(workspaces) {
}

/**
 **/
void Files::registerCommands(CommandTable* table) const {
    const Parts parts = parts_;
    table->press("project::load", [this]() { open(); });
    table->script("project::save", [this]() { return save(); });
    table->press("project::saveAs", [this]() { saveAs(); });
    table->press("project::export::gltf", [this]() { exportScene({ .name = "glTF files", .extensions = { ".glb", ".gltf" } }); });
    table->press("project::export::usd", [this]() { exportScene({ .name = "USD stages", .extensions = { ".usda", ".usdc", ".usd", ".usdz" } }); });
    table->press("project::export::rib", [this]() { exportScene({ .name = "RIB files", .extensions = { ".rib" } }); });
    table->press("project::import::gltf", [this]() { importScene({ .name = "glTF files", .extensions = { ".gltf", ".glb" } }); });
    table->press("project::import::usd", [this]() { importScene({ .name = "USD stages", .extensions = { ".usd", ".usda", ".usdc", ".usdz" } }); });
    table->press("project::import::textures", [this]() { importTextures(); });
    // there is no file to fill when no script names one
    table->script("project::import_scene", { { "file", script::Type::Text }, { "clip", script::Type::Text } },
        [this](script::Arguments* arguments) { return importNamed(arguments); });
    table->script("project::export_scene", { { "file", script::Type::Text } }, [this](script::Arguments* arguments) { return exportNamed(arguments); });
    // the prompt's buttons, in the order its answers are given
    table->press("project::prompt::answer0", [parts]() { parts.prompt->answer(0); });
    table->press("project::prompt::answer1", [parts]() { parts.prompt->answer(1); });
    table->press("project::prompt::answer2", [parts]() { parts.prompt->answer(2); });
}

/**
 **/
void Files::askBeforeDiscarding(const std::function<void()>& proceed) const {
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
bool Files::offerRecovery(const std::function<void()>& answered) const {
    const Parts parts = parts_;
    if (!parts.document->recoverable() || !parts.prompt) {
        return false;
    }
    const std::function<void()> after = answered ? answered : []() {};
    parts.prompt->open("Recover the unsaved changes to " + parts.document->project()->directory().filename().string() + "?", {
        { "Recover", [parts, after]() {
            parts.tools.cancel();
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
Ran Files::save() const {
    const std::expected<void, v3d::type::Failure> saved = parts_.document->save();
    if (!saved) {
        return parts_.reporter.refuse("The project could not be saved: " + saved.error().describe());
    }
    return {};
}

/**
 **/
void Files::open() const {
    askBeforeDiscarding([this]() {
        const bool discarding = parts_.document->dirty();
        // a project is opened by its manifest
        parts_.choice.open(parts_.document->project()->directory().parent_path(), { .name = "Projects", .extensions = { ".json" } },
            [this, discarding](const boost::filesystem::path& chosen) {
                if (discarding) {
                    read(chosen);
                    return;
                }
                // the editor's other windows take changes while the dialog is up, and those are
                // asked about as well
                askBeforeDiscarding([this, chosen]() { read(chosen); });
            });
    });
}

/**
 **/
void Files::read(const boost::filesystem::path& manifest) const {
    // a gesture under way is holding the mesh it started on, which the read is about to take out
    // of the scene
    parts_.tools.cancel();
    workspaces_->record();
    if (const std::expected<void, v3d::type::Failure> opened = parts_.document->open(manifest); !opened) {
        std::ignore = parts_.reporter.refuse("The project could not be opened: " + opened.error().describe());
        return;
    }
    workspaces_->projectChanged();
    offerRecovery();
}

/**
 **/
void Files::saveAs() const {
    // the name typed is the new project's directory, so no extension is added to it
    parts_.choice.save(parts_.document->project()->directory().parent_path(), {},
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
void Files::importScene(const v3d::ui::shell::FileDialog::Filter& kind) const {
    const Parts parts = parts_;
    parts.choice.open(parts.document->project()->directory().parent_path(), kind,
        [parts](const boost::filesystem::path& chosen) { std::ignore = parts.reporter.report(parts.document->importScene(chosen)); });
}

/**
 **/
v3d::ui::shell::FileDialog::Filter Files::images() {
    return { .name = "Images", .extensions = { ".png", ".exr", ".tif", ".tiff", ".tga", ".jpg", ".jpeg", ".bmp", ".hdr", ".psd", ".psb", ".dds" } };
}

/**
 **/
void Files::importTextures() const {
    const Parts parts = parts_;
    parts.choice.open(parts.document->project()->directory().parent_path(),
        images(),
        [parts](const boost::filesystem::path& chosen) {
            document::Document::Textures textures;
            for (const boost::shared_ptr<scene::item::Mesh>& mesh : parts.document->scene()->selected<scene::item::Mesh>()) {
                textures.into.wearers.push_back(mesh);
            }
            std::ignore = parts.reporter.report(parts.document->readTextures(chosen, textures));
        });
}

/**
 **/
Ran Files::importNamed(script::Arguments* arguments) const {
    if (!arguments->has("file")) {
        return parts_.reporter.refuse("import: a file is named, a glTF file or a USD stage");
    }
    // a relative file is read from the project's directory, wherever the editor was started
    const boost::filesystem::path named(arguments->text("file", []() { return std::string(); }));
    const boost::filesystem::path file = named.is_absolute() ? named : parts_.document->project()->directory() / named;
    // a clip left out is not filled, so the line that runs the import again leaves it out too
    const std::string clip = arguments->has("clip") ? arguments->text("clip", []() { return std::string(); }) : std::string();
    return parts_.reporter.report(parts_.document->importScene(file, clip));
}

/**
 **/
void Files::exportScene(const v3d::ui::shell::FileDialog::Filter& kind) const {
    parts_.choice.save(parts_.document->project()->directory(), kind,
        [this](const boost::filesystem::path& chosen) { std::ignore = exportTo(chosen); });
}

/**
 **/
Ran Files::exportNamed(script::Arguments* arguments) const {
    if (!arguments->has("file")) {
        return parts_.reporter.refuse("export: a file is named, a glTF file, a USD stage or a RIB file");
    }
    // a relative file is written in the project's directory, wherever the editor was started
    const boost::filesystem::path named(arguments->text("file", []() { return std::string(); }));
    return exportTo(named.is_absolute() ? named : parts_.document->project()->directory() / named);
}

/**
 **/
Ran Files::exportTo(const boost::filesystem::path& file) const {
    std::string extension = file.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    if (extension == ".rib") {
        return exportRib(file);
    }
    return parts_.reporter.report(parts_.document->exportScene(file));
}

/**
 **/
Ran Files::exportRib(const boost::filesystem::path& file) const {
    const scene::Scene& scene = *parts_.document->scene();
    const boost::shared_ptr<view::ViewPort> active = parts_.places.activeView();
    std::optional<v3d::type::camera::Profile> from;
    if (active && active->camera()) {
        from = view::shot(scene, *active);
    } else {
        const std::vector<boost::shared_ptr<scene::item::Camera>> selected = scene.selected<scene::item::Camera>();
        boost::shared_ptr<scene::item::Camera> camera = selected.size() == 1 ? selected.front() : nullptr;
        for (auto item = scene.items().begin(); !camera && item != scene.items().end(); ++item) {
            camera = scene::item::as<scene::item::Camera>(*item);
        }
        if (camera) {
            // the picture's size and aspect come from the render settings, so the view the
            // profile would otherwise keep them from is any view
            from = render::shotFrom(scene.evaluate(), camera, v3d::type::camera::Profile("view"));
        }
    }
    if (!from) {
        return parts_.reporter.refuse("a RIB export with no scene camera is seen at a view, and there is no active view");
    }
    // the picture is named beside the file, so rendering the file writes it there
    boost::filesystem::path picture = file;
    picture.replace_extension(".png");
    return parts_.reporter.report(parts_.document->exportRib(file, *from, picture.generic_string()));
}

};  // namespace v3d::editor::app::project
