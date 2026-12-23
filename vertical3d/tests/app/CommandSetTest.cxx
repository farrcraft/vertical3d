/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/CameraProfiles.h>
#include <api/engine/Settings.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/type/camera/Profile.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/Controller.h>
#include <vertical3d/src/app/CommandSet.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/RenderCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/script/Declarations.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>

#include <chrono>
#include <cstddef>
#include <map>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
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
#include <glm/vec3.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::script::Journal;

/**
 * Every command the editor registers, over a document holding a cube in a project in the
 * temporary directory, with no window: no areas, views or pointer, and no render view, file
 * dialog or prompt. A batch runs moya.exe where the build puts it. The commands are registered
 * before the document, the batch and the tools are made, as the editor registers them before it
 * starts.
 **/
struct Headless {
    Headless() :
        table(&commands, []() {}),
        project(boost::filesystem::temp_directory_path() / "v3d_command_set"),
        logger(boost::make_shared<v3d::log::Logger>()),
        set({ .reporter = reporter, .places = places, .tools = tools, .document = document, .playback = playback, .keys = keys,
            .curveKey = curveKey, .settings = settings, .profiles = profiles, .renderView = renderView, .batch = batch, .dialog = dialog,
            .prompt = prompt }) {
        boost::filesystem::remove_all(project);
        set.registerCommands(&table);
        reporter.logger = logger;
        reporter.journal = table.journal();
        places.logger = logger;
        document = boost::make_shared<v3d::editor::document::Document>(logger, project);
        playback = boost::make_shared<v3d::editor::control::Playback>(document);
        batch = boost::make_shared<v3d::editor::render::Batch>(logger, boost::filesystem::path(V3D_MOYA));
        profiles = boost::make_shared<v3d::engine::CameraProfiles>(logger);
        tools.camera = boost::make_shared<v3d::editor::tool::CameraControl>();
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), logger);
        tools.transform->commands(document->history());
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    }

    ~Headless() {
        // a batch still running writes into the project, so it ends before the project goes
        batch->cancel();
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Headless(const Headless&) = delete;
    Headless& operator=(const Headless&) = delete;

    /**
     * Add a perspective camera, give the timeline a number of frames from 1, and render pictures
     * of a size with a number of samples.
     * @return the name a batch gives the camera
     **/
    std::string filmed(int frames, const glm::uvec2& size, unsigned int samples) {
        BOOST_REQUIRE(document->createCamera(v3d::type::camera::Profile("front"), v3d::editor::scene::item::Camera::Projection::Perspective).has_value());
        std::string name;
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : document->scene()->items()) {
            if (boost::dynamic_pointer_cast<v3d::editor::scene::item::Camera>(item)) {
                name = "camera" + std::to_string(item->documentId());
            }
        }
        BOOST_REQUIRE(!name.empty());
        v3d::editor::scene::Timeline timeline = document->scene()->timeline();
        timeline.start = 1;
        timeline.end = frames;
        document->scene()->timeline(timeline);
        v3d::editor::scene::RenderSettings rendered = document->scene()->renderSettings();
        rendered.size = size;
        rendered.samples = samples;
        document->scene()->renderSettings(rendered);
        return name;
    }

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
    boost::shared_ptr<v3d::editor::render::Batch> batch;
    boost::shared_ptr<v3d::ui::shell::FileDialog> dialog;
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
 * A render, the render settings, a batch of a scene with no camera, and a camera or a light made
 * where a view is, each need a view or an area. With none each is refused with a notice that
 * says what it needed, and nothing is made. A stop with no render view has nothing to stop, and
 * is not refused.
 **/
BOOST_FIXTURE_TEST_CASE(the_commands_that_need_a_view_refuse_with_none, Headless) {
    const std::vector<std::pair<std::string, std::string>> needing{
        { "render::view", "a render is seen at a view, and there is no active view" },
        { "render::settings", "the render settings are shown in an area, and there are no areas" },
        { "render::batch", "a batch with no scene camera is seen at a view, and there is no active view" },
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

/**
 * A script makes a material by name, sets its base colour and its roughness, and assigns it to an
 * item. Each is one change in the history. A material or an input that is not there, a colour for a
 * number, and a workspace with no window to show it in are refused with a notice.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_builds_a_look, Headless) {
    const std::size_t depth = document->history()->undoDepth();
    BOOST_REQUIRE(table.run("material::create", { { "name", "Paint" } }));
    BOOST_REQUIRE(table.run("material::set", { { "material", "Paint" }, { "input", "base_color" }, { "color", { 0.5, 0.25, 0.125 } } }));
    BOOST_REQUIRE(table.run("material::set", { { "material", "Paint" }, { "input", "specular_roughness" }, { "value", 0.25 } }));
    BOOST_REQUIRE(table.run("material::assign", { { "items", { document->scene()->items().front()->name() } }, { "material", "Paint" } }));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 4);
    const boost::shared_ptr<const v3d::material::Material> paint = document->scene()->materialNamed("Paint");
    BOOST_REQUIRE(paint);
    const auto& inputs = v3d::material::test::required(paint->surface).inputs;
    const v3d::material::Constant colour = std::get<v3d::material::Constant>(inputs.at("base_color"));
    BOOST_CHECK(std::get<glm::vec3>(colour.value) == glm::vec3(0.5F, 0.25F, 0.125F));
    BOOST_CHECK_EQUAL(colour.colourSpace, "lin_rec709_scene");
    BOOST_CHECK_EQUAL(std::get<float>(std::get<v3d::material::Constant>(inputs.at("specular_roughness")).value), 0.25F);
    BOOST_CHECK_EQUAL(document->scene()->wearing(paint->id).size(), 1U);

    BOOST_CHECK(noticed(table.run("material::set", { { "material", "Rust" }, { "input", "base_color" }, { "color", { 1, 0, 0 } } })));
    BOOST_CHECK(noticed(table.run("material::set", { { "material", "Paint" }, { "input", "shine" }, { "value", 1 } })));
    BOOST_CHECK(noticed(table.run("material::set", { { "material", "Paint" }, { "input", "specular_roughness" }, { "color", { 1, 0, 0 } } })));
    BOOST_CHECK(noticed(table.run("material::set", { { "material", "Paint" }, { "input", "specular_roughness" }, { "value", 7 } })));
    BOOST_CHECK(noticed(table.run("material::assign", { { "material", "Rust" } })));
    BOOST_CHECK(noticed(table.run("workspace::open", { { "name", "Shading" } })));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 4);
}

/**
 * A script builds a pattern: it adds nodes, sets their inputs by what each takes, and links them.
 * What a material cannot take is refused with a notice.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_builds_a_pattern, Headless) {
    BOOST_REQUIRE(table.run("material::create", { { "name", "Stone" } }));
    const std::size_t depth = document->history()->undoDepth();
    BOOST_REQUIRE(table.run("material::add_node", { { "material", "Stone" }, { "definition", "ND_fractal3d_float" }, { "name", "grain" } }));
    BOOST_REQUIRE(table.run("material::set", { { "material", "Stone" }, { "node", "grain" }, { "input", "octaves" }, { "value", 5 } }));
    BOOST_REQUIRE(table.run("material::add_node", { { "material", "Stone" }, { "definition", "ND_displacement_float" } }));
    BOOST_REQUIRE(table.run("material::link",
        { { "material", "Stone" }, { "from", "grain" }, { "output", "out" }, { "terminal", "displacement" }, { "input", "displacement" } }));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 4);
    const boost::shared_ptr<const v3d::material::Material> stone = document->scene()->materialNamed("Stone");
    BOOST_REQUIRE(stone);
    BOOST_CHECK_EQUAL(std::get<int>(std::get<v3d::material::Constant>(stone->nodes.at("grain").inputs.at("octaves")).value), 5);
    BOOST_CHECK(v3d::material::test::required(stone->displacement).inputs.contains("displacement"));

    BOOST_CHECK(noticed(table.run("material::add_node", { { "material", "Stone" } })));
    BOOST_CHECK(noticed(table.run("material::add_node", { { "material", "Stone" }, { "definition", "ND_nothing" } })));
    BOOST_CHECK(noticed(table.run("material::set", { { "material", "Stone" }, { "node", "grain" }, { "input", "octaves" }, { "value", 1.5 } })));
    BOOST_CHECK(noticed(table.run("material::set", { { "material", "Stone" }, { "node", "gone" }, { "input", "octaves" }, { "value", 1 } })));
    BOOST_CHECK(noticed(table.run("material::link", { { "material", "Stone" }, { "from", "grain" } })));
    BOOST_CHECK(noticed(table.run("material::link", { { "material", "Stone" }, { "from", "grain" }, { "input", "base_color" } })));
    BOOST_CHECK(noticed(table.run("material::link",
        { { "material", "Stone" }, { "from", "grain" }, { "terminal", "light" }, { "input", "base_weight" } })));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 4);
}

/**
 * A batch of a scene with a camera needs no view. With no window it writes each frame's RIB file
 * and the picture moya.exe renders from it, and the caption's status counts them.
 **/
BOOST_FIXTURE_TEST_CASE(a_batch_with_a_scene_camera_runs_with_no_views, Headless) {
    const std::string name = filmed(2, glm::uvec2(32, 24), 1);
    BOOST_REQUIRE(table.run("render::batch", boost::json::object()));
    const boost::filesystem::path folder = project / "renders" / name;
    BOOST_CHECK(boost::filesystem::exists(folder / (name + ".0001.rib")));
    BOOST_CHECK(boost::filesystem::exists(folder / (name + ".0002.rib")));

    // as long as a few small frames could take on a slow machine
    constexpr std::chrono::milliseconds pause{ 20 };
    constexpr int tries = 3000;
    for (int attempt = 0; attempt < tries && batch->status().running; attempt++) {
        std::this_thread::sleep_for(pause);
    }
    const v3d::editor::render::Batch::Status status = batch->status();
    BOOST_CHECK(!status.running);
    BOOST_CHECK_EQUAL(status.total, 2U);
    BOOST_CHECK_EQUAL(status.done, 2U);
    BOOST_CHECK_EQUAL(status.failed, 0U);
    BOOST_CHECK(boost::filesystem::exists(folder / (name + ".0001.png")));
    BOOST_CHECK(boost::filesystem::exists(folder / (name + ".0002.png")));
}

/**
 * With no render view, Render Stop stops a batch: it ends the frame being rendered and starts no
 * other.
 **/
BOOST_FIXTURE_TEST_CASE(a_stop_with_no_views_ends_a_batch, Headless) {
    std::ignore = filmed(50, glm::uvec2(2048, 2048), 8);
    BOOST_REQUIRE(table.run("render::batch", boost::json::object()));
    BOOST_REQUIRE(batch->status().running);
    BOOST_REQUIRE(table.run("render::stop", boost::json::object()));
    const v3d::editor::render::Batch::Status status = batch->status();
    BOOST_CHECK(!status.running);
    BOOST_CHECK_LT(status.done, 50U);
}

/**
 * A batch of a scene with no camera and no view has nothing to render from. It is refused with a
 * notice, and writes nothing and starts nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_batch_with_no_camera_and_no_view_refuses, Headless) {
    const Ran outcome = table.run("render::batch", boost::json::object());
    BOOST_REQUIRE(!outcome);
    BOOST_CHECK_EQUAL(outcome.error().reason, "a batch with no scene camera is seen at a view, and there is no active view");
    BOOST_CHECK(noticed(outcome));
    BOOST_CHECK(!boost::filesystem::exists(project / "renders"));
    BOOST_CHECK(!batch->status().running);
    BOOST_CHECK_EQUAL(batch->status().total, 0U);
}

/**
 * How many frames a batch renders at once is the user's setting: render::batch_processes sets it on
 * the batch and in the user's settings, which the next run restores. A count that is not a whole
 * number from 1 to the machine's threads is refused, and one left out keeps the batch's own.
 **/
BOOST_FIXTURE_TEST_CASE(the_user_sets_how_many_frames_a_batch_renders_at_once, Headless) {
    settings = boost::make_shared<v3d::engine::Settings>("vertical3d_tests", "command_set", logger);
    if (!settings->path().empty()) {
        boost::filesystem::remove(settings->path());
    }
    const unsigned int most = v3d::editor::render::Batch::machineThreads();
    const std::size_t before = batch->processes();
    const std::string refused = "a batch renders a whole number of frames at once, from 1 to the machine's " + std::to_string(most) + " threads";
    for (const double count : { 0.0, 2.5, static_cast<double>(most) + 1.0 }) {
        const Ran outcome = table.run("render::batch_processes", boost::json::object{ { "count", count } });
        BOOST_REQUIRE(!outcome);
        BOOST_CHECK_EQUAL(outcome.error().reason, refused);
        BOOST_CHECK(noticed(outcome));
        BOOST_CHECK_EQUAL(batch->processes(), before);
    }

    BOOST_REQUIRE(table.run("render::batch_processes", boost::json::object{ { "count", 1 } }));
    BOOST_CHECK_EQUAL(batch->processes(), 1U);
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "a batch renders 1 frame at once");
    BOOST_REQUIRE(table.run("render::batch_processes", boost::json::object()));
    BOOST_CHECK_EQUAL(batch->processes(), 1U);

    // the next run reads the setting back, into a batch of its own
    if (!settings->path().empty()) {
        settings = boost::make_shared<v3d::engine::Settings>("vertical3d_tests", "command_set", logger);
        BOOST_REQUIRE(settings->load().value_or(false));
        BOOST_CHECK_EQUAL(settings->integer(v3d::editor::app::RenderCommands::PROCESSES, 0), 1);
        batch = boost::make_shared<v3d::editor::render::Batch>(logger, boost::filesystem::path(V3D_MOYA));
        batch->processes(most);
        set.renders().restore();
        BOOST_CHECK_EQUAL(batch->processes(), 1U);
        boost::filesystem::remove(settings->path());
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
