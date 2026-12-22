/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/project/WorkspaceSwitcher.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/tests/support/Dialogs.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {

/**
 * A switcher with no project, recording the windows it asks to be opened and
 * keeping the windows it is told are open.
 **/
struct Switched {
    Switched() :
        dialog(dialogs.dialog),
        choice({ .reporter = reporter, .dialog = dialog, .prompt = prompt }),
        switcher({ .reporter = reporter, .places = places, .document = document, .choice = choice }) {
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        places.logger = reporter.logger;
        places.keptWindows = [this]() { return open; };
        places.reopen = [this](const boost::json::array& windows) { reopened.push_back(windows); };
    }

    /**
     * @return a window of a width holding a render view, as a workspace keeps it
     **/
    static boost::json::object window(int width) {
        return boost::json::object{ { "width", width }, { "height", 200 },
            { "layout", boost::json::parse(R"({"root": {"editors": [{"kind": "render-view"}]}})") } };
    }

    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::test::Dialogs dialogs;
    boost::shared_ptr<v3d::ui::shell::FileDialog> dialog;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
    v3d::editor::app::project::FileChoice choice;
    v3d::editor::app::project::WorkspaceSwitcher switcher;
    boost::json::array open;
    std::vector<boost::json::array> reopened;
};

BOOST_AUTO_TEST_SUITE(workspace_switcher_test)

/**
 * A workspace that keeps a window opens it when it is shown, and one that keeps none closes
 * those open.
 **/
BOOST_AUTO_TEST_CASE(a_workspace_opens_the_windows_it_keeps) {
    Switched switched;
    boost::json::object first = boost::json::parse(R"({"name": "First", "root": {"editors": [{"kind": "outliner"}]}})").as_object();
    first["windows"] = boost::json::array{ Switched::window(300) };
    const boost::json::object second = boost::json::parse(R"({"name": "Second", "root": {"editors": [{"kind": "outliner"}]}})").as_object();
    const boost::json::object shipped{ { "workspaces", boost::json::array{ first, second } } };

    BOOST_REQUIRE(switched.switcher.start(&shipped));
    BOOST_REQUIRE_EQUAL(switched.reopened.size(), 1U);
    BOOST_REQUIRE_EQUAL(switched.reopened[0].size(), 1U);
    BOOST_CHECK_EQUAL(switched.reopened[0][0].as_object().at("width").as_int64(), 300);

    BOOST_REQUIRE(switched.switcher.show("Second"));
    BOOST_REQUIRE_EQUAL(switched.reopened.size(), 2U);
    BOOST_CHECK(switched.reopened[1].empty());
}

/**
 * The windows open when a workspace is left are kept with its arrangement, and come back when
 * it is shown again.
 **/
BOOST_AUTO_TEST_CASE(a_workspace_keeps_its_open_windows) {
    Switched switched;
    const boost::json::object shipped = boost::json::parse(R"({"workspaces": [
        {"name": "First", "root": {"editors": [{"kind": "outliner"}]}},
        {"name": "Second", "root": {"editors": [{"kind": "outliner"}]}}]})").as_object();
    BOOST_REQUIRE(switched.switcher.start(&shipped));

    switched.open = boost::json::array{ Switched::window(500) };
    switched.switcher.record();
    switched.open.clear();
    BOOST_REQUIRE(switched.switcher.show("Second"));
    BOOST_REQUIRE(switched.switcher.show("First"));
    BOOST_REQUIRE(!switched.reopened.empty());
    const boost::json::array& last = switched.reopened.back();
    BOOST_REQUIRE_EQUAL(last.size(), 1U);
    BOOST_CHECK_EQUAL(last[0].as_object().at("width").as_int64(), 500);
}

/**
 * Export Workspace writes the workspace shown under the name chosen, and Import Workspace reads
 * one back and shows it. Each starts beside the project, and a cancelled or failed dialog leaves
 * the workspace shown as it was.
 **/
BOOST_AUTO_TEST_CASE(a_workspace_is_written_to_and_read_from_the_file_chosen) {
    using v3d::ui::shell::FileDialog;
    const boost::filesystem::path scratch = boost::filesystem::temp_directory_path() / "v3d_workspace_switcher";
    boost::filesystem::remove_all(scratch);
    boost::filesystem::create_directories(scratch);
    Switched switched;
    switched.document = boost::make_shared<v3d::editor::document::Document>(switched.reporter.logger, scratch / "project");
    switched.reporter.journal = boost::make_shared<v3d::editor::script::Journal>();
    switched.places.areasChanged = []() {};
    const boost::json::object shipped = boost::json::parse(R"({"workspaces": [
        {"name": "First", "root": {"editors": [{"kind": "outliner"}]}},
        {"name": "Second", "root": {"editors": [{"kind": "outliner"}]}}]})").as_object();
    BOOST_REQUIRE(switched.switcher.start(&shipped));
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table(&commands, []() {});
    switched.switcher.registerCommands(&table);

    BOOST_REQUIRE(commands.invoke(v3d::event::Event("workspace::export")));
    BOOST_REQUIRE_EQUAL(switched.dialogs.asked.size(), 1U);
    BOOST_CHECK(switched.dialogs.asked[0].mode == FileDialog::Mode::Save);
    BOOST_CHECK(switched.dialogs.asked[0].location == scratch);
    BOOST_REQUIRE_EQUAL(switched.dialogs.asked[0].filters.size(), 1U);
    BOOST_CHECK(switched.dialogs.asked[0].filters[0].extensions == std::vector<std::string>{ ".json" });
    switched.dialogs.answer(std::optional<boost::filesystem::path>(scratch / "mine"));
    BOOST_REQUIRE(boost::filesystem::exists(scratch / "mine.json"));

    BOOST_REQUIRE(switched.switcher.show("Second"));
    BOOST_REQUIRE(commands.invoke(v3d::event::Event("workspace::import")));
    BOOST_CHECK(switched.dialogs.asked.back().mode == FileDialog::Mode::Open);
    switched.dialogs.answer(std::optional<boost::filesystem::path>());
    BOOST_CHECK_EQUAL(switched.switcher.shown(), "Second");
    BOOST_CHECK(switched.reporter.journal->entries().empty());

    BOOST_REQUIRE(commands.invoke(v3d::event::Event("workspace::import")));
    switched.dialogs.answer(v3d::type::fail("no portal"));
    BOOST_CHECK_EQUAL(switched.switcher.shown(), "Second");
    BOOST_CHECK_EQUAL(switched.reporter.journal->entries().size(), 1U);

    BOOST_REQUIRE(commands.invoke(v3d::event::Event("workspace::import")));
    switched.dialogs.answer(std::optional<boost::filesystem::path>(scratch / "mine.json"));
    BOOST_CHECK_NE(switched.switcher.shown(), "Second");
    boost::system::error_code error;
    boost::filesystem::remove_all(scratch, error);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
