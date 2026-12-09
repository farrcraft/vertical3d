/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/CameraProfiles.h>
#include <api/engine/Settings.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/Controller.h>
#include <vertical3d/src/app/CommandSet.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Declarations.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>

#include <cstddef>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::script::Journal;

/**
 * Every command the editor registers, over a document holding a cube in a project in the
 * temporary directory, with no window: no areas, views or pointer, and no render view, file
 * chooser or prompt. The commands are registered before the document and the tools are made,
 * as the editor registers them before it starts.
 **/
struct Headless {
    Headless() :
        table(&commands, []() {}),
        project(boost::filesystem::temp_directory_path() / "v3d_command_set"),
        logger(boost::make_shared<v3d::log::Logger>()),
        set({ .reporter = reporter, .places = places, .tools = tools, .document = document, .playback = playback, .keys = keys,
            .curveKey = curveKey, .settings = settings, .profiles = profiles, .renderView = renderView, .chooser = chooser,
            .prompt = prompt }) {
        boost::filesystem::remove_all(project);
        set.registerCommands(&table);
        reporter.logger = logger;
        reporter.journal = table.journal();
        places.logger = logger;
        document = boost::make_shared<v3d::editor::document::Document>(logger, project);
        playback = boost::make_shared<v3d::editor::control::Playback>(document);
        profiles = boost::make_shared<v3d::engine::CameraProfiles>(logger);
        tools.camera = boost::make_shared<v3d::editor::tool::CameraControl>();
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), logger);
        tools.transform->commands(document->history());
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    }

    ~Headless() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Headless(const Headless&) = delete;
    Headless& operator=(const Headless&) = delete;

    /**
     * @return whether the journal's last entry is the notice of a refusal
     **/
    bool noticed(const Ran& ran) const {
        const Journal::Entry& last = table.journal()->entries().back();
        return !ran && last.kind == Journal::Kind::Refused && last.text == ran.error().reason;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    boost::filesystem::path project;
    boost::shared_ptr<v3d::log::Logger> logger;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::control::Playback> playback;
    boost::shared_ptr<v3d::editor::selection::ChosenKeys> keys = boost::make_shared<v3d::editor::selection::ChosenKeys>();
    boost::shared_ptr<v3d::editor::selection::ChosenCurveKey> curveKey = boost::make_shared<v3d::editor::selection::ChosenCurveKey>();
    boost::shared_ptr<v3d::engine::Settings> settings;
    boost::shared_ptr<v3d::engine::CameraProfiles> profiles;
    boost::shared_ptr<v3d::editor::control::RenderView> renderView;
    boost::shared_ptr<v3d::ui::shell::FileChooser> chooser;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
    v3d::editor::app::CommandSet set;
};

BOOST_AUTO_TEST_SUITE(command_set_test)

/**
 * The set registers every command a script can run in the editor, so a case that runs the set's
 * commands runs all of them.
 **/
BOOST_AUTO_TEST_CASE(the_set_holds_every_command_a_script_can_run) {
    const Headless headless;
    const v3d::editor::Controller engine("");
    BOOST_CHECK(v3d::editor::script::declarations(headless.table.scripted()) == engine.declarations());
}

/**
 * Every command a script can run, run with nothing given and no window, either acts or refuses
 * and says why in a notice. None throws or reads a view that is not there.
 **/
BOOST_FIXTURE_TEST_CASE(every_command_acts_or_refuses_with_no_views, Headless) {
    const std::map<std::string, std::vector<v3d::editor::script::Parameter>> scripted = table.scripted();
    BOOST_TEST(scripted.size() >= 50U);
    for (const auto& [name, parameters] : scripted) {
        BOOST_TEST_CONTEXT(name) {
            Ran outcome;
            BOOST_CHECK_NO_THROW(outcome = table.run(name, boost::json::object()));
            BOOST_CHECK(outcome || noticed(outcome));
        }
    }
}

/**
 * A render, the render settings, a batch, and a camera or a light made where a view is, each
 * need a view or an area. With none each is refused with a notice that says what it needed, and
 * nothing is made. A stop with no render view has nothing to stop, and is not refused.
 **/
BOOST_FIXTURE_TEST_CASE(the_commands_that_need_a_view_refuse_with_none, Headless) {
    const std::vector<std::pair<std::string, std::string>> needing{
        { "render::view", "a render is seen at a view, and there is no active view" },
        { "render::settings", "the render settings are shown in an area, and there are no areas" },
        { "render::batch", "a batch is run by the render view, and there is none" },
        { "create::perspective::camera", "a camera is made at a view, and there is no active view" },
        { "create::ortho::camera", "a camera is made at a view, and there is no active view" },
        { "create::light::point", "a light is made at a view, and there is no active view" },
        { "create::light::distant", "a light is made at a view, and there is no active view" },
        { "create::light::spot", "a light is made at a view, and there is no active view" },
    };
    const std::size_t items = document->scene()->items().size();
    const std::size_t depth = document->history()->undoDepth();
    for (const auto& [name, refusal] : needing) {
        BOOST_TEST_CONTEXT(name) {
            const Ran outcome = table.run(name, boost::json::object());
            BOOST_REQUIRE(!outcome);
            BOOST_CHECK_EQUAL(outcome.error().reason, refusal);
            BOOST_CHECK(noticed(outcome));
        }
    }
    BOOST_CHECK_EQUAL(document->scene()->items().size(), items);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    BOOST_CHECK(table.run("render::stop", boost::json::object()));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
