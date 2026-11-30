/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/ProjectFiles.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/tool/Transform.h>

#include <fstream>
#include <string>
#include <tuple>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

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
