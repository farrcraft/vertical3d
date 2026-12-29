/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/event/Commands.h>
#include <api/engine/Launch.h>
#include <api/engine/Settings.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>

#include <cstdint>
#include <expected>
#include <fstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::script::Journal;

/**
 * The edit commands bound into a runtime, over a document holding a cube, in a project in the
 * temporary directory that is removed before and after the case.
 **/
struct Console {
    Console() :
        table(&commands, []() {}),
        scripting(&table),
        project(boost::filesystem::temp_directory_path() / "v3d_scripting"),
        logger(boost::make_shared<v3d::log::Logger>()) {
        boost::filesystem::remove_all(project);
        reporter.logger = logger;
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(logger, project);
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), logger);
        v3d::editor::app::EditCommands({ .reporter = reporter, .places = places, .tools = tools, .document = document, .keys = keys,
            .curveKey = curveKey, .settings = settings }).registerCommands(&table);
        scripting.bind();
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        cube = document->scene()->named("Cube");
        BOOST_REQUIRE(cube);
    }

    ~Console() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    /**
     * Run a line, and @return the kind and text of each entry it added to the journal
     **/
    std::vector<std::pair<Journal::Kind, std::string>> typed(const std::string& line) {
        const std::uint64_t before = table.journal()->last();
        scripting.line(line);
        std::vector<std::pair<Journal::Kind, std::string>> added;
        for (const Journal::Entry& entry : table.journal()->entries()) {
            if (entry.number > before) {
                added.emplace_back(entry.kind, entry.text);
            }
        }
        return added;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    boost::filesystem::path project;
    boost::shared_ptr<v3d::log::Logger> logger;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::selection::ChosenKeys> keys = boost::make_shared<v3d::editor::selection::ChosenKeys>();
    boost::shared_ptr<v3d::editor::selection::ChosenCurveKey> curveKey = boost::make_shared<v3d::editor::selection::ChosenCurveKey>();
    boost::shared_ptr<v3d::engine::Settings> settings;
    boost::shared_ptr<v3d::editor::scene::item::Item> cube;
};

using Added = std::vector<std::pair<Journal::Kind, std::string>>;

BOOST_AUTO_TEST_SUITE(scripting_test)

/**
 * A line runs the commands it calls, with the arguments it gives, and the journal lists the
 * line, each command and what it said.
 **/
BOOST_FIXTURE_TEST_CASE(a_line_runs_commands, Console) {
    const Added added = typed("for (const frame of [1, 24]) { timeline.set({ items: ['Cube'], frame }); }");
    BOOST_REQUIRE_EQUAL(added.size(), 5U);
    BOOST_CHECK(added[0].first == Journal::Kind::Typed);
    BOOST_CHECK_EQUAL(added[1].second, R"(timeline.set({ items: ["Cube"], frame: 1 }))");
    BOOST_CHECK(added[2].first == Journal::Kind::Done);
    BOOST_CHECK_EQUAL(added[3].second, R"(timeline.set({ items: ["Cube"], frame: 24 }))");
    BOOST_CHECK(document->scene()->keyedFrames({ cube }) == (std::vector<float>{ 1.0F, 24.0F }));
}

/**
 * A command that refuses stops the line with its refusal, as an Error the line could catch.
 **/
BOOST_FIXTURE_TEST_CASE(a_refusal_stops_the_line, Console) {
    const Added added = typed("timeline.set({ items: ['Sphere'] });\ntimeline.set({ items: ['Cube'] });");
    BOOST_REQUIRE_EQUAL(added.size(), 4U);
    BOOST_CHECK(added[2].first == Journal::Kind::Refused);
    BOOST_CHECK(added[3].first == Journal::Kind::Failed);
    BOOST_CHECK_EQUAL(added[3].second, "1:9 Error: set key: there is no item called Sphere");
    BOOST_CHECK(document->scene()->keyedFrames({ cube }).empty());

    const Added caught = typed("try { edit.undo(); edit.undo(); } catch (e) { console.log('caught', e.message) }");
    BOOST_REQUIRE(!caught.empty());
    BOOST_CHECK(caught.back().first == Journal::Kind::Said);
    BOOST_CHECK(caught.back().second.starts_with("caught "));
}

/**
 * Arguments that do not suit a command are refused before it runs.
 **/
BOOST_FIXTURE_TEST_CASE(arguments_that_do_not_suit_are_refused, Console) {
    BOOST_CHECK(typed("timeline.set({ frame: 'one' })").back().second.ends_with("Error: timeline.set: frame is a whole number"));
    BOOST_CHECK(typed("edit.undo(5)").back().second.ends_with("Error: edit.undo takes one object of arguments"));
    BOOST_CHECK(typed("edit.undo({}, {})").back().second.ends_with("Error: edit.undo takes one object of arguments"));
    BOOST_CHECK(typed("timeline.auto_key({ colour: 1 })").back().second.ends_with("Error: timeline.auto_key: it takes no argument called colour"));
}

/**
 * console.log lists what it is given, a string as it is and anything else as JSON, and a line
 * that comes to a value lists that.
 **/
BOOST_FIXTURE_TEST_CASE(what_a_line_says_is_listed, Console) {
    BOOST_CHECK(typed("console.log('frames', [1, 2], { a: true })") ==
        (Added{ { Journal::Kind::Typed, "console.log('frames', [1, 2], { a: true })" }, { Journal::Kind::Said, R"(frames [1,2] {"a":true})" } }));
    BOOST_CHECK(typed("let n: number = 6; n * 7") == (Added{ { Journal::Kind::Typed, "let n: number = 6; n * 7" }, { Journal::Kind::Said, "42" } }));
    BOOST_CHECK(typed("enum E { A }").back() == (std::pair<Journal::Kind, std::string>{ Journal::Kind::Failed,
        "1:1 an enum cannot be erased, so a script cannot hold one. An object of constants can stand in for it" }));
}

/**
 * A startup script that does not run to its end gives the reason to the editor, which refuses to
 * start with it. A command line with no script runs nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_startup_script_that_stops_says_why, Console) {
    const boost::filesystem::path file = project.parent_path() / "v3d_scripting_startup.ts";
    std::ofstream(file.string()) << "edit.hide({ items: ['Sphere'] });";
    v3d::engine::Launch launch;
    BOOST_CHECK(scripting.startup(launch, *logger));

    launch.rest = { "--script" };
    const std::expected<void, v3d::type::Failure> none = scripting.startup(launch, *logger);
    BOOST_REQUIRE(!none);
    BOOST_CHECK_EQUAL(none.error().reason, "--script needs the script file to run");

    launch.rest = { "--script", (project / "missing.ts").string() };
    const std::expected<void, v3d::type::Failure> missing = scripting.startup(launch, *logger);
    BOOST_REQUIRE(!missing);
    BOOST_CHECK_EQUAL(missing.error().reason, "the script " + (project / "missing.ts").string() + " cannot be read");

    launch.rest = { "--script", file.string() };
    const std::expected<void, v3d::type::Failure> stopped = scripting.startup(launch, *logger);
    boost::system::error_code error;
    boost::filesystem::remove(file, error);
    BOOST_REQUIRE(!stopped);
    BOOST_CHECK(stopped.error().reason.find("hide: there is no item called Sphere") != std::string::npos);
}

/**
 * A script file may run for longer than a console line, since it may make a whole scene. A line
 * after it is still stopped, so one that never ends does not hold the editor.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_file_runs_for_longer_than_a_line, Console) {
    const std::string waits = "const from = Date.now(); while (Date.now() - from < 1200) { } edit.hide({ items: ['Cube'] });";
    const boost::filesystem::path file = project.parent_path() / "v3d_scripting_long.ts";
    std::ofstream(file.string()) << "{ " << waits << " }";
    v3d::engine::Launch launch;
    launch.rest = { "--script", file.string() };
    const std::expected<void, v3d::type::Failure> ran = scripting.startup(launch, *logger);
    boost::system::error_code error;
    boost::filesystem::remove(file, error);
    BOOST_CHECK_MESSAGE(ran, (ran ? std::string() : ran.error().describe()));
    BOOST_CHECK(!cube->shown().views);

    const Added stopped = typed("{ " + waits + " }");
    BOOST_REQUIRE(!stopped.empty());
    BOOST_CHECK(stopped.back().first == Journal::Kind::Failed);
    BOOST_CHECK(stopped.back().second.find("ran past its time") != std::string::npos);
}

/**
 * A script's change of a key's interpolation, and of the interpolation of new keys, and the
 * command table's runs of them give the same scene and history.
 **/
BOOST_AUTO_TEST_CASE(an_interpolation_from_a_script_is_the_tables) {
    Console scripted;
    Console run;
    for (const Console* console : { &scripted, &run }) {
        BOOST_REQUIRE(console->document->key({ console->cube }, 1).has_value());
    }
    const Added lines = scripted.typed(
        "timeline.interpolation({ interpolation: 'linear', items: ['Cube'], path: 'translation.x', frame: 1 }); "
        "timeline.new_key_interpolation({ interpolation: 'step' }); timeline.set({ items: ['Cube'], frame: 12 })");
    BOOST_REQUIRE_GE(lines.size(), 7U);
    BOOST_CHECK(lines.back().first == Journal::Kind::Done);
    BOOST_REQUIRE(run.table.run("timeline::interpolation",
        boost::json::parse(R"({"interpolation": "linear", "items": ["Cube"], "path": "translation.x", "frame": 1})").as_object()));
    BOOST_CHECK_EQUAL(lines[1].second, run.table.journal()->entries().at(run.table.journal()->entries().size() - 2).text);
    BOOST_REQUIRE(run.table.run("timeline::new_key_interpolation", boost::json::parse(R"({"interpolation": "step"})").as_object()));
    BOOST_REQUIRE(run.table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 12})").as_object()));

    for (const Console* console : { &scripted, &run }) {
        const v3d::editor::scene::Curves curves = console->document->scene()->curves(console->cube->id());
        BOOST_CHECK(curves.at("translation.x").keys()[0].interpolation == v3d::animation::Curve::Interpolation::Linear);
        BOOST_CHECK(curves.at("translation.y").keys()[0].interpolation == v3d::animation::Curve::Interpolation::Bezier);
        BOOST_CHECK(curves.at("translation.y").keys()[1].interpolation == v3d::animation::Curve::Interpolation::Step);
    }
    BOOST_CHECK(scripted.document->scene()->curves(scripted.cube->id()) == run.document->scene()->curves(run.cube->id()));
    BOOST_CHECK_EQUAL(scripted.document->history()->undoDepth(), run.document->history()->undoDepth());
    for (const Console* console : { &scripted, &run }) {
        const boost::shared_ptr<v3d::editor::command::Command> key = console->document->history()->undo();
        const boost::shared_ptr<v3d::editor::command::Command> interpolation = console->document->history()->undo();
        BOOST_REQUIRE(key);
        BOOST_REQUIRE(interpolation);
        BOOST_CHECK_EQUAL(key->name(), "set key");
        BOOST_CHECK_EQUAL(interpolation->name(), "interpolation");
    }
}

/**
 * A script's change of rotation order and the command table's run of it give the same scene and
 * history. The item's order, rotation and curves match, and so does the change undo takes back.
 **/
BOOST_AUTO_TEST_CASE(a_rotation_order_from_a_script_is_the_tables) {
    Console scripted;
    Console run;
    for (const Console* console : { &scripted, &run }) {
        console->cube->rotation(v3d::editor::scene::fromEuler(glm::vec3(20.0F, 70.0F, 10.0F), v3d::editor::scene::item::Item::Order::XYZ));
        BOOST_REQUIRE(console->document->key({ console->cube }, 1).has_value());
        console->cube->rotation(v3d::editor::scene::fromEuler(glm::vec3(80.0F, -30.0F, 45.0F), v3d::editor::scene::item::Item::Order::XYZ));
        BOOST_REQUIRE(console->document->key({ console->cube }, 12).has_value());
    }
    const Added lines = scripted.typed("edit.rotation_order({ items: ['Cube'], order: 'YZX', keep_pose: true })");
    BOOST_REQUIRE_GE(lines.size(), 3U);
    BOOST_CHECK(lines.back().first == Journal::Kind::Done);
    const boost::json::object given = boost::json::parse(R"({"items": ["Cube"], "order": "YZX", "keep_pose": true})").as_object();
    BOOST_REQUIRE(run.table.run("edit::rotation_order", given));
    BOOST_CHECK_EQUAL(lines[1].second, run.table.journal()->entries().at(run.table.journal()->entries().size() - 2).text);

    for (const Console* console : { &scripted, &run }) {
        BOOST_CHECK(console->cube->order() == v3d::editor::scene::item::Item::Order::YZX);
        BOOST_CHECK_EQUAL(console->document->history()->undoDepth(), 4U);
    }
    BOOST_CHECK(scripted.cube->rotation() == run.cube->rotation());
    BOOST_CHECK(scripted.document->scene()->curves(scripted.cube->id()) == run.document->scene()->curves(run.cube->id()));
    const boost::shared_ptr<v3d::editor::command::Command> first = scripted.document->history()->undo();
    const boost::shared_ptr<v3d::editor::command::Command> second = run.document->history()->undo();
    BOOST_REQUIRE(first);
    BOOST_REQUIRE(second);
    BOOST_CHECK_EQUAL(first->name(), second->name());
}

/**
 * A script's placement and the command table's run of it give the same scene and history. The
 * rotation is turned in the item's own order, and auto key keys what was set in both.
 **/
BOOST_AUTO_TEST_CASE(a_placement_from_a_script_is_the_tables) {
    Console scripted;
    Console run;
    for (const Console* console : { &scripted, &run }) {
        console->cube->order(v3d::editor::scene::item::Item::Order::YZX);
        BOOST_REQUIRE(console->document->autoKey(true).has_value());
    }
    const Added lines = scripted.typed("transform.place({ items: ['Cube'], translation: [1, 2, 3], rotation: [10, 20, 30] })");
    BOOST_REQUIRE_GE(lines.size(), 3U);
    BOOST_CHECK(lines.back().first == Journal::Kind::Done);
    const boost::json::object given = boost::json::parse(R"({"items": ["Cube"], "translation": [1, 2, 3], "rotation": [10, 20, 30]})").as_object();
    BOOST_REQUIRE(run.table.run("transform::place", given));
    BOOST_CHECK_EQUAL(lines[1].second, run.table.journal()->entries().at(run.table.journal()->entries().size() - 2).text);

    for (const Console* console : { &scripted, &run }) {
        BOOST_CHECK(console->cube->translation() == glm::vec3(1.0F, 2.0F, 3.0F));
        BOOST_CHECK(console->cube->rotation() == v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), v3d::editor::scene::item::Item::Order::YZX));
        BOOST_CHECK_EQUAL(console->document->scene()->curves(console->cube->id()).size(), 6U);
    }
    BOOST_CHECK(scripted.document->scene()->curves(scripted.cube->id()) == run.document->scene()->curves(run.cube->id()));
    BOOST_CHECK_EQUAL(scripted.document->history()->undoDepth(), run.document->history()->undoDepth());
    const boost::shared_ptr<v3d::editor::command::Command> first = scripted.document->history()->undo();
    const boost::shared_ptr<v3d::editor::command::Command> second = run.document->history()->undo();
    BOOST_REQUIRE(first);
    BOOST_REQUIRE(second);
    BOOST_CHECK_EQUAL(first->name(), "place");
    BOOST_CHECK_EQUAL(second->name(), "place");
}

/**
 * A script names a lattice's points as it names a mesh's, moves them in the lattice's own space,
 * and sets one number of an offset by its path. A point the lattice does not have is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_moves_the_points_of_a_lattice, Console) {
    using v3d::editor::scene::item::lattice::Cage;
    using v3d::editor::scene::item::lattice::Lattice;
    BOOST_REQUIRE(document->createLattice(Cage({ 2, 2, 2 })).has_value());
    const boost::shared_ptr<Lattice> lattice = v3d::editor::scene::item::as<Lattice>(document->scene()->named("Lattice"));
    BOOST_REQUIRE(lattice);
    lattice->scale(glm::vec3(4.0F));
    typed("transform.poly.move({ parts: [\"Lattice.v[7]\"], offset: [0.5, 0, 0] })");
    typed("edit.set({ items: [\"Lattice\"], path: \"point.0.y\", value: -0.25 })");
    BOOST_CHECK_CLOSE(lattice->cage().offset(7).x, 0.5F, 0.001F);
    BOOST_CHECK(lattice->cage().offset(0) == glm::vec3(0.0F, -0.25F, 0.0F));
    const Cage moved = lattice->cage();
    typed("transform.poly.move({ parts: [\"Lattice.v[8]\"], offset: [0.5, 0, 0] })");
    BOOST_CHECK(lattice->cage() == moved);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
