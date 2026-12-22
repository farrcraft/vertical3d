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
#include <api/type/camera/Profile.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/ProjectFiles.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/tool/Transform.h>

#include <deque>
#include <fstream>
#include <iterator>
#include <string>
#include <tuple>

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
        files({ .reporter = reporter, .places = places, .document = document, .transform = transform, .chooser = chooser, .prompt = prompt }, nullptr) {
        boost::filesystem::remove_all(project);
        reporter.logger = logger;
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(logger, project);
        transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), logger);
        prompt = boost::make_shared<v3d::ui::shell::Prompt>(nullptr);
        files.registerCommands(&table);
    }

    ~Files() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Files(const Files&) = delete;
    Files& operator=(const Files&) = delete;

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    boost::filesystem::path project;
    boost::shared_ptr<v3d::log::Logger> logger;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::tool::Transform> transform;
    boost::shared_ptr<v3d::ui::shell::FileChooser> chooser;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
    v3d::editor::app::ProjectFiles files;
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
 * File > Import > Texture Set opens the chooser on images alone. The one chosen is read with the
 * rest of its set into a new material, which the selected mesh wears, and one undo takes both back.
 **/
BOOST_FIXTURE_TEST_CASE(a_chosen_image_is_read_with_its_set, Files) {
    chooser = boost::make_shared<v3d::ui::shell::FileChooser>(nullptr);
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

    BOOST_REQUIRE(commands.invoke(v3d::event::Event("project::import::textures")));
    BOOST_REQUIRE(chooser->visible());
    BOOST_REQUIRE(chooser->list(project));
    chooser->name("Robot_Roughness.png");
    BOOST_REQUIRE(chooser->accept());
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

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
