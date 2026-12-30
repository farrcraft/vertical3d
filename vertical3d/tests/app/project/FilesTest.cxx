/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/Writer.h>
#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/app/project/Files.h>
#include <vertical3d/src/app/project/WorkspaceSwitcher.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/tests/support/Dialogs.h>

#include <algorithm>
#include <deque>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

/**
 * The project's commands registered over a document whose project is in the temporary
 * directory, which is removed before and after the case.
 **/
struct Files {
    Files() :
        table(&commands, []() {}),
        project(boost::filesystem::temp_directory_path() / "v3d_project_files"),
        logger(boost::make_shared<v3d::log::Logger>()),
        dialog(dialogs.dialog),
        choice({ .reporter = reporter, .dialog = dialog, .prompt = prompt }),
        workspaces({ .reporter = reporter, .places = places, .document = document, .choice = choice }),
        files({ .reporter = reporter, .places = places, .document = document, .tools = tools, .choice = choice, .prompt = prompt }, &workspaces) {
        boost::filesystem::remove_all(project);
        reporter.logger = logger;
        places.logger = logger;
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(logger, project);
        tools.make(document, logger, [this](const std::string& reason) { std::ignore = reporter.refuse(reason); });
        prompt = boost::make_shared<v3d::ui::shell::Prompt>(nullptr);
        files.registerCommands(&table);
        const boost::json::object shipped = boost::json::parse(R"({"workspaces": [{"name": "First", "root": {"editors": [{"kind": "outliner"}]}}]})").as_object();
        BOOST_REQUIRE(workspaces.start(&shipped));
    }

    ~Files() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Files(const Files&) = delete;
    Files& operator=(const Files&) = delete;

    /**
     * Send a menu's command.
     **/
    void press(const std::string& command) {
        BOOST_REQUIRE(commands.invoke(v3d::event::Event(command)));
    }

    /**
     * Answer the dialog that is up with a file.
     **/
    void choose(const boost::filesystem::path& file) {
        dialogs.answer(std::optional<boost::filesystem::path>(file));
    }

    void cancel() {
        dialogs.answer(std::optional<boost::filesystem::path>());
    }

    /**
     * Write a project holding one cube beside the case's own.
     * @return its manifest
     **/
    boost::filesystem::path other() const {
        const boost::filesystem::path at = project / "other";
        v3d::editor::document::Document made(logger, at);
        std::ignore = made.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        BOOST_REQUIRE(made.save().has_value());
        return at / "project.json";
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    boost::filesystem::path project;
    boost::shared_ptr<v3d::log::Logger> logger;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::Tools tools;
    v3d::editor::test::Dialogs dialogs;
    boost::shared_ptr<v3d::ui::shell::FileDialog> dialog;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
    v3d::editor::app::project::FileChoice choice;
    v3d::editor::app::project::WorkspaceSwitcher workspaces;
    v3d::editor::app::project::Files files;
};

BOOST_AUTO_TEST_SUITE(project_files_test)

/**
 * A save that cannot write the project is refused, so a script that saves stops there rather
 * than carrying on as if its work were kept.
 **/
BOOST_FIXTURE_TEST_CASE(a_save_that_fails_is_refused, Files) {
    // a file where the project's directory should be, so nothing can be written into it
    std::ofstream(project.string()) << "not a project";
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);

    const v3d::editor::app::Ran refused = table.run("project::save", boost::json::object());
    BOOST_REQUIRE(!refused);
    BOOST_CHECK(refused.error().reason.find(project.string()) != std::string::npos);
    BOOST_CHECK(document->dirty());
}

/**
 * A save that writes the project is not refused, and leaves the document saved.
 **/
BOOST_FIXTURE_TEST_CASE(a_save_that_writes_is_not_refused, Files) {
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    BOOST_CHECK(table.run("project::save", boost::json::object()));
    BOOST_CHECK(!document->dirty());
}

/**
 * An import a script runs reads the file it names, a relative one from the project's directory and
 * an absolute one where it is, and is listed as the line that runs it again. It is one change, so
 * one undo takes it back. With no file named it is refused, and imports nothing.
 **/
BOOST_FIXTURE_TEST_CASE(an_import_reads_the_file_a_script_names, Files) {
    const v3d::editor::app::Ran unnamed = table.run("project::import_scene", boost::json::object());
    BOOST_REQUIRE(!unnamed);
    BOOST_CHECK_EQUAL(unnamed.error().reason, "import: a file is named, a glTF file or a USD stage");
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);

    // the working directory holds no pillars.glb, so only the project's copy can be read
    const boost::filesystem::path shipped = boost::filesystem::absolute("data/scripts/examples/pillars.glb");
    BOOST_REQUIRE(!boost::filesystem::exists("pillars.glb"));
    boost::filesystem::create_directories(project);
    boost::filesystem::copy_file(shipped, project / "pillars.glb");
    BOOST_REQUIRE(table.run("project::import_scene", { { "file", "pillars.glb" } }));
    const std::deque<v3d::editor::script::Journal::Entry>& entries = table.journal()->entries();
    BOOST_REQUIRE_GE(entries.size(), 2U);
    BOOST_CHECK_EQUAL(entries[entries.size() - 2].text, "project.import_scene({ file: \"pillars.glb\" })");
    BOOST_CHECK_EQUAL(entries.back().text, "imported 2 items from pillars.glb");
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> left =
        boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(document->scene()->named("LeftPillar"));
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> right =
        boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(document->scene()->named("RightPillar"));
    BOOST_REQUIRE(left);
    BOOST_REQUIRE(right);
    BOOST_CHECK(left->geometry() == right->geometry());

    BOOST_REQUIRE(table.run("project::import_scene", { { "file", shipped.string() } }));
    BOOST_CHECK_EQUAL(document->scene()->count(), 4U);
    std::ignore = document->undo();
    BOOST_CHECK_EQUAL(document->scene()->count(), 2U);

    // a file that cannot be read is refused with the reason
    const v3d::editor::app::Ran missing = table.run("project::import_scene", { { "file", "missing.glb" } });
    BOOST_REQUIRE(!missing);
    BOOST_CHECK_NE(missing.error().reason.find("missing.glb"), std::string::npos);
    BOOST_CHECK_EQUAL(document->scene()->count(), 2U);
}

/**
 * A script names the clip that keys the figures of a file. One that no figure has is refused, and
 * so is a clip that is no text.
 **/
BOOST_FIXTURE_TEST_CASE(an_import_plays_the_clip_a_script_names, Files) {
    const std::string rig = std::string(V3D_RIG_DATA) + "/figure.glb";
    const v3d::editor::app::Ran unknown = table.run("project::import_scene", { { "file", rig }, { "clip", "dance" } });
    BOOST_REQUIRE(!unknown);
    BOOST_CHECK_EQUAL(unknown.error().reason, "import: no figure in figure.glb has a clip called dance");
    BOOST_CHECK(!table.run("project::import_scene", { { "file", rig }, { "clip", 3 } }));
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_REQUIRE(table.run("project::import_scene", { { "file", rig }, { "clip", "wave" } }));
    BOOST_CHECK(document->scene()->named("figure"));
    BOOST_CHECK(std::ranges::any_of(document->scene()->items(), [this](const auto& each) { return !document->scene()->curves(each->id()).empty(); }));
}

/**
 * File > Import > Texture Set opens the dialog on images alone. The one chosen is read with the
 * rest of its set into a new material, which the selected mesh wears, and one undo takes both back.
 **/
BOOST_FIXTURE_TEST_CASE(a_chosen_image_is_read_with_its_set, Files) {
    boost::filesystem::create_directories(project);
    const v3d::image::Image grey(glm::uvec2(2U), v3d::image::Image::Format::Grey, v3d::image::Image::ChannelType::Integer8);
    const v3d::image::Encoded bytes = v3d::image::production::encode(grey, "png", "");
    BOOST_REQUIRE(bytes.has_value());
    for (const std::string name : { "Robot_Roughness.png", "Robot_Metallic.png" }) {
        BOOST_REQUIRE(v3d::asset::writeFile(project / name, *bytes).has_value());
    }
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube =
        boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(document->scene()->items().front());
    cube->selected(true);

    press("project::import::textures");
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 1U);
    BOOST_REQUIRE_EQUAL(dialogs.asked[0].filters.size(), 1U);
    BOOST_CHECK_EQUAL(dialogs.asked[0].filters[0].name, "Images");
    choose(project / "Robot_Roughness.png");
    const boost::shared_ptr<const v3d::material::Material> made = document->scene()->materialNamed("Robot");
    BOOST_REQUIRE(made);
    BOOST_CHECK(made->surface && made->surface->inputs.contains("base_metalness"));
    BOOST_CHECK(cube->worn(0) == made->id);
    std::ignore = document->undo();
    BOOST_CHECK(document->scene()->materials().empty());
    BOOST_CHECK(cube->worn(0).nil());
}

/**
 * An export a script runs writes the file it names, a relative one into the project's directory,
 * as glTF, USD or RIB by its extension, and is listed as the line that runs it again. With no
 * file named, or a format the editor does not write, it is refused and writes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(an_export_writes_the_file_a_script_names, Files) {
    const v3d::editor::app::Ran unnamed = table.run("project::export_scene", boost::json::object());
    BOOST_REQUIRE(!unnamed);
    BOOST_CHECK_EQUAL(unnamed.error().reason, "export: a file is named, a glTF file, a USD stage or a RIB file");

    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    std::ignore = document->createCamera(v3d::type::camera::Profile("front"), v3d::editor::scene::item::Camera::Projection::Perspective);
    for (const char* const name : { "robot.glb", "robot.usda", "robot.rib" }) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_REQUIRE(table.run("project::export_scene", { { "file", name } }));
            BOOST_CHECK(boost::filesystem::exists(project / name));
            const std::deque<v3d::editor::script::Journal::Entry>& entries = table.journal()->entries();
            BOOST_REQUIRE_GE(entries.size(), 2U);
            BOOST_CHECK_EQUAL(entries[entries.size() - 2].text, std::string("project.export_scene({ file: \"") + name + "\" })");
        }
    }

    const v3d::editor::app::Ran wrong = table.run("project::export_scene", { { "file", "robot.obj" } });
    BOOST_REQUIRE(!wrong);
    BOOST_CHECK_EQUAL(wrong.error().reason, "export: robot.obj is neither glTF nor USD");
    BOOST_CHECK(!boost::filesystem::exists(project / "robot.obj"));
}

/**
 * With no active view a RIB export is seen from a scene camera, and names the picture beside the
 * file, which rendering it writes. With no view and no camera it has nothing to be seen from: it
 * is refused, and writes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_rib_export_with_no_view_is_seen_from_a_scene_camera, Files) {
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    const v3d::editor::app::Ran refused = table.run("project::export_scene", { { "file", "shot.rib" } });
    BOOST_REQUIRE(!refused);
    BOOST_CHECK_EQUAL(refused.error().reason, "a RIB export with no scene camera is seen at a view, and there is no active view");
    BOOST_CHECK(!boost::filesystem::exists(project / "shot.rib"));

    std::ignore = document->createCamera(v3d::type::camera::Profile("front"), v3d::editor::scene::item::Camera::Projection::Perspective);
    BOOST_REQUIRE(table.run("project::export_scene", { { "file", "shot.rib" } }));
    std::ifstream file((project / "shot.rib").string());
    BOOST_REQUIRE(file.is_open());
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    BOOST_CHECK_NE(text.find((project / "shot.png").generic_string()), std::string::npos);
}

/**
 * What follows recovery runs once it is answered, never before. A startup script run then works
 * on the scene the answer left, and a Recover given after it cannot replace what it did.
 **/
BOOST_FIXTURE_TEST_CASE(what_follows_recovery_waits_for_the_answer, Files) {
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    document->tick(v3d::editor::document::Document::autosaveInterval);
    BOOST_REQUIRE(document->recoverable());

    int followed = 0;
    BOOST_CHECK(files.offerRecovery([&followed]() { followed++; }));
    BOOST_CHECK(prompt->visible());
    BOOST_CHECK_EQUAL(followed, 0);

    prompt->answer(0);
    BOOST_CHECK_EQUAL(followed, 1);
}

/**
 * With nothing to recover, nothing is asked, and what follows is the caller's to run at once.
 **/
BOOST_FIXTURE_TEST_CASE(nothing_to_recover_asks_nothing, Files) {
    int followed = 0;
    BOOST_CHECK(!files.offerRecovery([&followed]() { followed++; }));
    BOOST_CHECK(!prompt->visible());
    BOOST_CHECK_EQUAL(followed, 0);
}

/**
 * What each menu item asks the platform for: opening or saving, the kinds of file, and where the
 * dialog starts. A project never saved has no directory, so an export starts above it.
 **/
BOOST_FIXTURE_TEST_CASE(each_command_asks_for_its_own_files, Files) {
    using Mode = v3d::ui::shell::FileDialog::Mode;
    struct Asked final {
        std::string command;
        Mode mode;
        std::vector<std::string> extensions;
        boost::filesystem::path location;
    };
    const boost::filesystem::path above = project.parent_path();
    const auto check = [this](const Asked& expected) {
        BOOST_TEST_CONTEXT(expected.command) {
            press(expected.command);
            const v3d::ui::shell::FileDialog::Request& asked = dialogs.asked.back();
            BOOST_CHECK(asked.mode == expected.mode);
            BOOST_CHECK(asked.location == expected.location);
            BOOST_CHECK(expected.extensions.empty() ? asked.filters.empty() :
                asked.filters.size() == 1 && asked.filters[0].extensions == expected.extensions);
            cancel();
        }
    };
    check({ .command = "project::load", .mode = Mode::Open, .extensions = { ".json" }, .location = above });
    check({ .command = "project::saveAs", .mode = Mode::Save, .extensions = {}, .location = above });
    check({ .command = "project::import::gltf", .mode = Mode::Open, .extensions = { ".gltf", ".glb" }, .location = above });
    check({ .command = "project::import::usd", .mode = Mode::Open, .extensions = { ".usd", ".usda", ".usdc", ".usdz" }, .location = above });
    check({ .command = "project::export::gltf", .mode = Mode::Save, .extensions = { ".glb", ".gltf" }, .location = above });
    boost::filesystem::create_directories(project);
    check({ .command = "project::export::usd", .mode = Mode::Save, .extensions = { ".usda", ".usdc", ".usd", ".usdz" }, .location = project });
    check({ .command = "project::export::rib", .mode = Mode::Save, .extensions = { ".rib" }, .location = project });
    BOOST_CHECK_EQUAL(dialogs.asked.size(), 7U);
    BOOST_CHECK(table.journal()->entries().empty());
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_CHECK(!document->dirty());
}

/**
 * The project chosen replaces the document. A cancelled dialog and one that fails leave it, and
 * the failure is refused with its reason.
 **/
BOOST_FIXTURE_TEST_CASE(a_project_chosen_is_opened, Files) {
    const boost::filesystem::path manifest = other();
    press("project::load");
    cancel();
    press("project::load");
    dialogs.answer(v3d::type::fail("no portal"));
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "No file was chosen: no portal");
    BOOST_CHECK(document->project()->directory() == project);
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);

    press("project::load");
    choose(manifest);
    BOOST_CHECK(document->project()->directory() == manifest.parent_path());
    BOOST_CHECK_EQUAL(document->scene()->count(), 1U);
}

/**
 * Unsaved changes are asked about before the dialog is shown, and Discard answers for the open.
 * Changes made while the dialog is up are asked about before they are lost.
 **/
BOOST_FIXTURE_TEST_CASE(an_open_asks_about_unsaved_changes, Files) {
    const boost::filesystem::path manifest = other();
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    press("project::load");
    BOOST_REQUIRE(prompt->visible());
    BOOST_CHECK(dialogs.asked.empty());
    prompt->answer(2);
    BOOST_CHECK(dialogs.asked.empty());

    press("project::load");
    prompt->answer(1);
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 1U);
    choose(manifest);
    BOOST_CHECK(!prompt->visible());
    BOOST_CHECK_EQUAL(document->scene()->count(), 1U);

    press("project::load");
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 2U);
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    choose(manifest);
    BOOST_REQUIRE(prompt->visible());
    BOOST_CHECK_EQUAL(document->scene()->count(), 2U);
    prompt->answer(1);
    BOOST_CHECK_EQUAL(document->scene()->count(), 1U);
}

/**
 * Save As makes a directory of the name chosen, with no extension added, and works in it. A
 * cancelled dialog and one that fails write nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_project_is_saved_under_the_name_chosen, Files) {
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    press("project::saveAs");
    cancel();
    press("project::saveAs");
    dialogs.answer(v3d::type::fail("no portal"));
    BOOST_CHECK(document->dirty());
    BOOST_CHECK(!boost::filesystem::exists(project));

    press("project::saveAs");
    choose(project / "mine");
    BOOST_CHECK(!document->dirty());
    BOOST_CHECK(document->project()->directory() == project / "mine");
    BOOST_CHECK(boost::filesystem::exists(project / "mine" / "project.json"));
}

/**
 * An export writes the file chosen, with its format's first extension when it was typed with
 * none, and an import reads one. A cancelled dialog and one that fails do neither.
 **/
BOOST_FIXTURE_TEST_CASE(a_scene_goes_to_and_from_the_file_chosen, Files) {
    std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    press("project::export::gltf");
    cancel();
    press("project::export::gltf");
    dialogs.answer(v3d::type::fail("no portal"));
    BOOST_CHECK(!boost::filesystem::exists(project));
    press("project::export::gltf");
    choose(project / "robot");
    BOOST_REQUIRE(boost::filesystem::exists(project / "robot.glb"));

    press("project::import::gltf");
    cancel();
    press("project::import::gltf");
    dialogs.answer(v3d::type::fail("no portal"));
    BOOST_CHECK_EQUAL(document->scene()->count(), 1U);
    press("project::import::gltf");
    choose(project / "robot.glb");
    BOOST_CHECK_EQUAL(document->scene()->count(), 2U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
