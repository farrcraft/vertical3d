/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Json.h>
#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/engine/Settings.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/AreaCommands.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/PlaybackCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Keys.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/CurveKey.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/AreaLayout.h>

#include <cstddef>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::script::Journal;
using v3d::editor::script::Type;

/**
 * A command table over the engine's registry, counting the read backs that follow a command.
 **/
struct Table {
    Table() :
        table(&commands, [this]() { after++; }) {
    }

    /**
     * @return the text of each journal entry, oldest first
     **/
    std::vector<std::string> journal() const {
        std::vector<std::string> texts;
        for (const Journal::Entry& entry : table.journal()->entries()) {
            texts.push_back(entry.text);
        }
        return texts;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    int after = 0;
};

/**
 * The edit commands over a document holding a cube, in a project in the temporary directory
 * that is removed before and after the case.
 **/
struct Edits : Table {
    Edits() :
        project(boost::filesystem::temp_directory_path() / "v3d_command_table"),
        logger(boost::make_shared<v3d::log::Logger>()) {
        boost::filesystem::remove_all(project);
        reporter.logger = logger;
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(logger, project);
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), logger);
        v3d::editor::app::EditCommands({ .reporter = reporter, .places = places, .tools = tools, .document = document, .keys = keys,
            .curveKey = curveKey, .settings = settings }).registerCommands(&table);
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        cube = document->scene()->named("Cube");
        BOOST_REQUIRE(cube);
    }

    ~Edits() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Edits(const Edits&) = delete;
    Edits& operator=(const Edits&) = delete;

    boost::filesystem::path project;
    boost::shared_ptr<v3d::log::Logger> logger;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::selection::ChosenKeys> keys = boost::make_shared<v3d::editor::selection::ChosenKeys>();
    boost::shared_ptr<v3d::editor::selection::ChosenCurveKey> curveKey = boost::make_shared<v3d::editor::selection::ChosenCurveKey>();
    boost::shared_ptr<v3d::engine::Settings> settings;
    boost::shared_ptr<v3d::editor::control::Playback> playback;
    boost::shared_ptr<v3d::editor::scene::item::Item> cube;
};

/**
 * Why a command refused, or nothing when it did not.
 **/
std::string refusal(const Ran& ran) {
    return ran ? std::string() : ran.error().reason;
}

BOOST_AUTO_TEST_SUITE(command_table_test)

/**
 * A command a script can run is run by a key with nothing given, fills what it takes, and is
 * listed as the line that runs it again with what it filled. The read back follows it.
 **/
BOOST_FIXTURE_TEST_CASE(a_key_runs_a_command_and_lists_its_line, Table) {
    int ran = 0;
    table.script("timeline::set", { { "items", Type::Items }, { "frame", Type::Integer } }, [&ran](v3d::editor::script::Arguments* arguments) -> Ran {
        arguments->integer("frame", []() { return 24; });
        ran++;
        return {};
    });
    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::set")));
    BOOST_CHECK_EQUAL(ran, 1);
    BOOST_CHECK_EQUAL(after, 1);
    BOOST_CHECK(journal() == std::vector<std::string>{ "timeline.set({ frame: 24 })" });
    BOOST_CHECK(table.scripted().at("timeline::set").size() == 2U);
}

/**
 * A script runs a command with what it gives, and a command it cannot run, or an argument that
 * does not suit, is refused without running anything.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_runs_a_command_with_its_arguments, Table) {
    std::optional<int> frame;
    table.script("timeline::set", { { "frame", Type::Integer } }, [&frame](v3d::editor::script::Arguments* arguments) -> Ran {
        frame = arguments->integer("frame", []() { return 1; });
        return {};
    });
    table.press("search::open", []() {});

    BOOST_CHECK(table.run("timeline::set", boost::json::parse(R"({"frame": 7})").as_object()));
    BOOST_CHECK_EQUAL(frame.value_or(0), 7);
    BOOST_CHECK_EQUAL(after, 1);

    frame.reset();
    BOOST_CHECK_EQUAL(refusal(table.run("timeline::set", boost::json::parse(R"({"frame": "7"})").as_object())),
        "timeline.set: frame is a whole number");
    BOOST_CHECK_EQUAL(refusal(table.run("search::open", {})), "no command a script can run is called search.open");
    BOOST_CHECK_EQUAL(refusal(table.run("nothing::here", {})), "no command a script can run is called nothing.here");
    BOOST_CHECK(!frame);
    BOOST_CHECK_EQUAL(after, 1);
    BOOST_CHECK(journal() == std::vector<std::string>{ "timeline.set({ frame: 7 })" });
}

/**
 * What a command returns is what a script is told, whatever the journal lists: a refusal it
 * did not say in a notice is still a refusal.
 **/
BOOST_FIXTURE_TEST_CASE(a_command_s_refusal_is_the_script_s, Table) {
    table.script("edit::undo", []() -> Ran { return v3d::type::fail("nothing to undo"); });
    BOOST_CHECK_EQUAL(refusal(table.run("edit::undo", {})), "nothing to undo");
    BOOST_CHECK(journal() == std::vector<std::string>{ "edit.undo()" });
    BOOST_CHECK_EQUAL(after, 1);
}

/**
 * A name registered a second time is refused, as a press's is, and the first stays.
 **/
BOOST_FIXTURE_TEST_CASE(a_second_script_of_a_name_is_refused, Table) {
    int first = 0;
    table.script("edit::undo", [&first]() -> Ran {
        first++;
        return {};
    });
    table.script("edit::undo", []() -> Ran {
        BOOST_ERROR("the second handler ran");
        return {};
    });
    table.press("edit::redo", []() {});
    table.script("edit::redo", []() -> Ran { return {}; });
    BOOST_CHECK(table.refused() == (std::vector<std::string>{ "edit::undo", "edit::redo" }));
    BOOST_CHECK(table.run("edit::undo", {}));
    BOOST_CHECK_EQUAL(first, 1);
    BOOST_CHECK(!table.scripted().contains("edit::redo"));
}

/**
 * Each check is read when the checks are asked for, so it says what the editor holds then, and a
 * group's checks come in the group's order.
 **/
BOOST_FIXTURE_TEST_CASE(a_check_reads_the_state_it_names, Table) {
    bool on = false;
    table.check("view::show::grid", [&on]() { return on; });
    table.checks([&on]() { return std::vector<std::pair<std::string, bool>>{ { "transform::select", !on }, { "transform::scale", on } }; });
    BOOST_CHECK(table.checked() == (std::vector<std::pair<std::string, bool>>{ { "view::show::grid", false }, { "transform::select", true },
        { "transform::scale", false } }));
    on = true;
    BOOST_CHECK(table.checked() == (std::vector<std::pair<std::string, bool>>{ { "view::show::grid", true }, { "transform::select", false },
        { "transform::scale", true } }));
}

/**
 * Auto key is checked while the document keys as it changes.
 **/
BOOST_FIXTURE_TEST_CASE(auto_key_is_checked_while_it_is_on, Edits) {
    const auto checked = [this]() {
        for (const auto& [command, on] : table.checked()) {
            if (command == "timeline::auto_key") {
                return std::optional<bool>(on);
            }
        }
        return std::optional<bool>();
    };
    BOOST_CHECK(checked() == std::optional<bool>(document->scene()->timeline().autoKey));
    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::auto_key")));
    BOOST_CHECK(checked() == std::optional<bool>(document->scene()->timeline().autoKey));
}

/**
 * Set Key from a key keys the selected items at the current frame, and is listed with both, then
 * what it said. From a script it keys the items it names at the frame it names.
 **/
BOOST_FIXTURE_TEST_CASE(set_key_takes_its_items_and_frame, Edits) {
    cube->selected(true);
    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::set")));
    const std::vector<std::string> keyed = journal();
    BOOST_REQUIRE_GE(keyed.size(), 2U);
    BOOST_CHECK_EQUAL(keyed[keyed.size() - 2], R"(timeline.set({ items: ["Cube"], frame: 1 }))");
    BOOST_CHECK(table.journal()->entries().back().kind == Journal::Kind::Done);

    cube->selected(false);
    BOOST_CHECK(table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 24})").as_object()));
    const std::vector<float> frames = document->scene()->keyedFrames({ cube });
    BOOST_CHECK(frames == (std::vector<float>{ 1.0F, 24.0F }));

    // a refusal in a notice is the run's refusal too
    BOOST_CHECK_EQUAL(refusal(table.run("timeline::set", boost::json::parse(R"({"items": ["Sphere"]})").as_object())),
        "set key: there is no item called Sphere");
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "set key: there is no item called Sphere");
    BOOST_CHECK(table.journal()->entries().back().kind == Journal::Kind::Refused);
}

/**
 * Delete Keys from a key deletes the chosen keys, and is listed with them, so its line deletes
 * the same keys again. From a script it deletes the keys it names, chosen or not. A deleted key
 * stops being chosen.
 **/
BOOST_FIXTURE_TEST_CASE(delete_keys_takes_its_keys, Edits) {
    BOOST_REQUIRE(table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 1})").as_object()));
    BOOST_REQUIRE(table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 24})").as_object()));
    keys->choose({ .item = cube->id(), .frame = 24.0F });
    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::delete_keys")));
    const std::vector<std::string> deleted = journal();
    BOOST_REQUIRE_GE(deleted.size(), 2U);
    BOOST_CHECK_EQUAL(deleted[deleted.size() - 2], R"(timeline.delete_keys({ keys: ["Cube@24"] }))");
    BOOST_CHECK(document->scene()->keyedFrames({ cube }) == (std::vector<float>{ 1.0F }));
    BOOST_CHECK(keys->all().empty());

    BOOST_CHECK_EQUAL(refusal(table.run("timeline::delete_keys", boost::json::parse(R"({"keys": ["Cube@5"]})").as_object())),
        "delete keys: Cube has no key on frame 5");
    BOOST_CHECK(table.run("timeline::delete_keys", boost::json::parse(R"({"keys": ["Cube@1"]})").as_object()));
    BOOST_CHECK(document->scene()->keyedFrames({ cube }).empty());
}

/**
 * A camera or a light made from a script is made where its line says, and a camera with the lens
 * it says, without an active view. From a key with no active view there is nowhere to make one.
 **/
BOOST_FIXTURE_TEST_CASE(a_camera_and_a_light_are_made_where_the_line_says, Edits) {
    BOOST_CHECK(commands.invoke(v3d::event::Event("create::perspective::camera")));
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "a camera is made at a view, and there is no active view");

    BOOST_REQUIRE(table.run("create::perspective::camera", boost::json::parse(
        R"({"translation": [1, 2, 3], "rotation": [0, 90, 0], "fov": 40, "extent": 2, "near": 0.5, "far": 50})").as_object()));
    const std::vector<boost::shared_ptr<v3d::editor::scene::item::Camera>> cameras = document->scene()->selected<v3d::editor::scene::item::Camera>();
    BOOST_REQUIRE_EQUAL(cameras.size(), 1U);
    BOOST_CHECK(cameras[0]->translation() == glm::vec3(1.0F, 2.0F, 3.0F));
    BOOST_CHECK_CLOSE(cameras[0]->lens().fov, 40.0F, 0.001F);
    BOOST_CHECK_CLOSE(cameras[0]->lens().extent, 2.0F, 0.001F);
    BOOST_CHECK(cameras[0]->lens().clipping == glm::vec2(0.5F, 50.0F));
    // a quarter turn about y faces the camera's z along the world's x
    const glm::vec3 facing = cameras[0]->rotation() * glm::vec3(0.0F, 0.0F, 1.0F);
    BOOST_CHECK_SMALL(facing.x - 1.0F, 0.0001F);
    BOOST_CHECK_SMALL(facing.z, 0.0001F);

    BOOST_CHECK_EQUAL(refusal(table.run("create::light::spot", boost::json::parse(R"({"translation": [4, 5, 6]})").as_object())),
        "a light is made at a view, and there is no active view");
    BOOST_REQUIRE(table.run("create::light::spot", boost::json::parse(R"({"translation": [4, 5, 6], "rotation": [0, 0, 0]})").as_object()));
    const std::vector<boost::shared_ptr<v3d::editor::scene::item::Light>> lights = document->scene()->selected<v3d::editor::scene::item::Light>();
    BOOST_REQUIRE_EQUAL(lights.size(), 1U);
    BOOST_CHECK(lights[0]->translation() == glm::vec3(4.0F, 5.0F, 6.0F));
    BOOST_CHECK(lights[0]->emission().type == v3d::editor::scene::item::Light::Type::Spot);
}

/**
 * Auto key from a key turns it the other way, and is listed with the way it turned, so running
 * the line again sets it rather than flipping it.
 **/
BOOST_FIXTURE_TEST_CASE(auto_key_is_listed_with_its_state, Edits) {
    const bool was = document->scene()->timeline().autoKey;
    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::auto_key")));
    BOOST_CHECK_EQUAL(document->scene()->timeline().autoKey, !was);
    const std::string line = std::string("timeline.auto_key({ on: ") + (was ? "false" : "true") + " })";
    BOOST_CHECK_EQUAL(table.journal()->entries().front().text, line);

    BOOST_CHECK_EQUAL(refusal(table.run("timeline::auto_key", boost::json::parse(was ? R"({"on": false})" : R"({"on": true})").as_object())),
        was ? "auto key is already off" : "auto key is already on");
    BOOST_CHECK_EQUAL(document->scene()->timeline().autoKey, !was);
}

/**
 * A move to a key from a key is listed with the selected items whose keys it went to. A play
 * toggle is listed with the way it turned. Each line then does the same again, whatever is
 * selected or playing.
 **/
BOOST_FIXTURE_TEST_CASE(playback_is_listed_with_what_it_read, Edits) {
    playback = boost::make_shared<v3d::editor::control::Playback>(document);
    v3d::editor::app::PlaybackCommands({ .reporter = reporter, .document = document, .playback = playback }).registerCommands(&table);
    cube->selected(true);
    BOOST_CHECK(table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 12})").as_object()));
    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::playback::next_key")));
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, R"(timeline.playback.next_key({ items: ["Cube"] }))");
    BOOST_CHECK_EQUAL(document->scene()->timeline().frame, 12);

    // a script's items are the ones it names, whatever is selected
    cube->selected(false);
    document->goTo(1);
    BOOST_CHECK(table.run("timeline::playback::last_key", boost::json::parse(R"({"items": ["Cube"]})").as_object()));
    BOOST_CHECK_EQUAL(document->scene()->timeline().frame, 12);
    BOOST_CHECK_EQUAL(refusal(table.run("timeline::playback::first_key", boost::json::parse(R"({"items": ["Sphere"]})").as_object())),
        "first key: there is no item called Sphere");

    BOOST_CHECK(commands.invoke(v3d::event::Event("timeline::playback::toggle")));
    BOOST_CHECK(playback->playing());
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "timeline.playback.toggle({ on: true })");
    BOOST_CHECK(table.run("timeline::playback::toggle", boost::json::parse(R"({"on": true})").as_object()));
    BOOST_CHECK(playback->playing());
}

/**
 * A modelling operation from a key needs its select mask, and is listed with the parts it
 * worked on. From a script it chooses its mask and selects the parts it names first, which must
 * all be of the kind it works on.
 **/
BOOST_FIXTURE_TEST_CASE(a_modelling_operation_takes_its_parts, Edits) {
    BOOST_REQUIRE(tools.select->mask() != v3d::editor::selection::SelectMask::Face);
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::inset_face")));
    BOOST_CHECK(table.journal()->entries().back().kind == Journal::Kind::Refused);
    BOOST_CHECK_EQUAL(table.journal()->entries()[table.journal()->entries().size() - 2].text, "transform.poly.inset_face()");

    BOOST_CHECK(table.run("transform::poly::inset_face", boost::json::parse(R"({"parts": ["Cube.f[0]"]})").as_object()));
    BOOST_CHECK(table.journal()->entries().back().kind == Journal::Kind::Done);
    BOOST_CHECK_EQUAL(table.journal()->entries()[table.journal()->entries().size() - 2].text, R"(transform.poly.inset_face({ parts: ["Cube.f[0]"] }))");
    BOOST_CHECK(cube->selected());
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Face);

    // parts of another kind are refused, and the mask and the selection stay as they were
    tools.selectMask(v3d::editor::selection::SelectMask::Edge);
    document->scene()->components().select(cube->id(), v3d::editor::scene::item::Component::Edge, 1, true);
    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::inset_face", boost::json::parse(R"({"parts": ["Cube.f[0]", "Cube.v[0]"]})").as_object())),
        "inset face: Cube.v[0] is not of the kind of part written .f");
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Edge);
    BOOST_CHECK(document->scene()->components().of(cube->id(), v3d::editor::scene::item::Component::Edge) == (std::vector<v3d::brep::Index>{ 1 }));
    BOOST_CHECK(document->scene()->components().of(cube->id(), v3d::editor::scene::item::Component::Vertex).empty());

    // a change of mask clears the parts, so the face is chosen again under the new one
    tools.select->mask(v3d::editor::selection::SelectMask::Face);
    document->scene()->components().select(cube->id(), v3d::editor::scene::item::Component::Face, 0, true);
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::extrude_face")));
    BOOST_CHECK_EQUAL(table.journal()->entries()[table.journal()->entries().size() - 2].text, R"(transform.poly.extrude_face({ parts: ["Cube.f[0]"] }))");

    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::extrude_face", boost::json::parse(R"({"parts": ["Cube.f[99]"]})").as_object())),
        "extrude face: Cube has no part 99 of the kind Cube.f[99] names");
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "extrude face: Cube has no part 99 of the kind Cube.f[99] names");
}

/**
 * An attribute command from a key and from a script gives the same mesh and the same history,
 * and is listed with its parts. A crease or a colour works on two kinds of part: the parts a
 * script names choose the kind, and with none named the select mask in force does. Neither has a
 * value to fill, so one left out is refused before anything is selected.
 **/
BOOST_FIXTURE_TEST_CASE(an_attribute_command_takes_its_parts_and_value, Edits) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(cube)->geometry();
    using Component = v3d::editor::scene::item::Component;
    const v3d::editor::selection::SelectMask was = tools.select->mask();
    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::crease", boost::json::parse(R"({"parts": ["Cube.e[0]"]})").as_object())),
        "crease: a sharpness from 0 to 10 is given");
    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::color", boost::json::parse(R"({"parts": ["Cube.f[0]"]})").as_object())),
        "color: a color is given as its linear red, green and blue");
    BOOST_CHECK(tools.select->mask() == was);

    // from a script, then the same from a key once undone
    BOOST_CHECK(table.run("transform::poly::shade_smooth", boost::json::parse(R"({"parts": ["Cube.f[1]"]})").as_object()));
    const v3d::brep::Attributes scripted = mesh->attributes();
    BOOST_CHECK(!scripted.values<bool>(v3d::brep::Attributes::FLAT)->at(1));
    const std::size_t depth = document->history()->undoDepth();
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(document->scene()->components().selected(cube->id(), Component::Face, 1));
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::shade_smooth")));
    BOOST_CHECK_EQUAL(table.journal()->entries()[table.journal()->entries().size() - 2].text, R"(transform.poly.shade_smooth({ parts: ["Cube.f[1]"] }))");
    BOOST_CHECK(mesh->attributes() == scripted);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    BOOST_CHECK_EQUAL(document->undo().value_or(v3d::editor::document::Done{}).message, "undo shade smooth");

    // the parts named choose the kind of part, and the mask that selects it
    BOOST_CHECK(table.run("transform::poly::crease", boost::json::parse(R"({"parts": ["Cube.v[1]"], "sharpness": 3})").as_object()));
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Vertex);
    BOOST_CHECK_EQUAL(mesh->attributes().values<float>(v3d::brep::Attributes::POINT_CREASE)->at(1), 3.0F);
    BOOST_CHECK(table.run("transform::poly::crease", boost::json::parse(R"({"parts": ["Cube.e[0]"], "sharpness": 12})").as_object()));
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Edge);
    const v3d::brep::Index edge = mesh->edge(0)->fullEdge();
    BOOST_CHECK_EQUAL(mesh->attributes().values<float>(v3d::brep::Attributes::EDGE_CREASE)->at(edge), 10.0F);

    // a key works on the parts of the mask in force
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::clear_crease")));
    BOOST_CHECK_EQUAL(table.journal()->entries()[table.journal()->entries().size() - 2].text, R"(transform.poly.clear_crease({ parts: ["Cube.e[0]"] }))");
    BOOST_CHECK_EQUAL(mesh->attributes().values<float>(v3d::brep::Attributes::EDGE_CREASE)->at(edge), 0.0F);
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::mark_sharp")));
    BOOST_CHECK(mesh->attributes().values<bool>(v3d::brep::Attributes::SHARP)->at(edge));
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::clear_crease")));
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "clear crease: the selected parts hold the value already");

    tools.selectMask(v3d::editor::selection::SelectMask::Face);
    BOOST_CHECK(commands.invoke(v3d::event::Event("transform::poly::clear_crease")));
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "clear crease needs the edge or vertex select mask");

    BOOST_CHECK(table.run("transform::poly::color", boost::json::parse(R"({"parts": ["Cube.f[2]"], "color": [1, 0, 0]})").as_object()));
    BOOST_CHECK((v3d::brep::colorOf(*mesh, v3d::brep::Domain::Face, { 2 }) == glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));
    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::color", boost::json::parse(R"({"parts": ["Cube.e[0]"], "color": [1, 0, 0]})").as_object())),
        "color: Cube.e[0] is not of the kind of part written .v");
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Face);
}

/**
 * Project UVs takes its faces and its rectangle, which is the whole texture but for the corners
 * given, and is listed with what it was given.
 **/
BOOST_FIXTURE_TEST_CASE(project_uvs_takes_its_faces_and_rectangle, Edits) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(cube)->geometry();
    const auto bounds = [&mesh](v3d::brep::Index face) {
        const std::vector<glm::vec2>& uvs = *mesh->attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
        glm::vec2 least(2.0F);
        glm::vec2 most(-2.0F);
        for (const v3d::brep::Index corner : v3d::brep::faceLoop(*mesh, face)) {
            least = glm::min(least, uvs[corner]);
            most = glm::max(most, uvs[corner]);
        }
        return std::pair{ least, most };
    };
    BOOST_CHECK(table.run("transform::poly::project_uvs", boost::json::parse(R"({"parts": ["Cube.f[1]"], "min": [0.5, 0.25]})").as_object()));
    BOOST_CHECK(bounds(1) == std::pair(glm::vec2(0.5F, 0.25F), glm::vec2(1.0F)));
    BOOST_CHECK_EQUAL(table.journal()->entries()[table.journal()->entries().size() - 2].text,
        R"(transform.poly.project_uvs({ parts: ["Cube.f[1]"], min: [0.5, 0.25] }))");
    BOOST_CHECK(table.run("transform::poly::project_uvs", boost::json::parse(R"({"parts": ["Cube.f[2]"], "max": [0.5, 0.25]})").as_object()));
    BOOST_CHECK(bounds(2) == std::pair(glm::vec2(0.0F), glm::vec2(0.5F, 0.25F)));
    BOOST_CHECK_EQUAL(document->undo().value_or(v3d::editor::document::Done{}).message, "undo project uvs");

    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::project_uvs", boost::json::parse(R"({"parts": ["Cube.f[1]"], "min": [1, 0]})").as_object())),
        "project uvs: the rectangle's max is above and to the right of its min");
    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::project_uvs", boost::json::parse(R"({"parts": ["Cube.v[1]"]})").as_object())),
        "project uvs: Cube.v[1] is not of the kind of part written .f");
}

/**
 * Make Unique from a key gives the selected items geometry of their own, and is listed with them.
 * From a script it takes the items it names, and one that shares nothing is refused.
 **/
BOOST_FIXTURE_TEST_CASE(make_unique_takes_its_items, Edits) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> shown = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(cube);
    BOOST_REQUIRE(shown);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> twin = boost::make_shared<v3d::editor::scene::item::Mesh>(shown->geometry());
    twin->name("Twin");
    document->scene()->add(twin);
    document->scene()->deselect();
    twin->selected(true);
    BOOST_CHECK(commands.invoke(v3d::event::Event("edit::make_unique")));
    const std::vector<std::string> made = journal();
    BOOST_REQUIRE_GE(made.size(), 2U);
    BOOST_CHECK_EQUAL(made[made.size() - 2], R"(edit.make_unique({ items: ["Twin"] }))");
    BOOST_CHECK(shown->geometry() != twin->geometry());

    BOOST_CHECK_EQUAL(refusal(table.run("edit::make_unique", boost::json::parse(R"({"items": ["Twin"]})").as_object())),
        "make unique: no mesh given shares its geometry");
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(shown->geometry() == twin->geometry());
    BOOST_CHECK(table.run("edit::make_unique", boost::json::parse(R"({"items": ["Twin"]})").as_object()));
    BOOST_CHECK(shown->geometry() != twin->geometry());
}

/**
 * A rotation order is given to the items a script names, by the order's name, as one change. An
 * order the editor does not take, no order, and an order the item has already are each refused,
 * and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_rotation_order_takes_its_items_and_its_name, Edits) {
    const std::size_t made = document->history()->undoDepth();
    const auto refused = [this, made](const std::string& given, const std::string& reason) {
        BOOST_TEST_CONTEXT(given) {
            BOOST_CHECK_EQUAL(refusal(table.run("edit::rotation_order", boost::json::parse(given).as_object())), reason);
            BOOST_CHECK(cube->order() == v3d::editor::scene::item::Item::Order::XYZ);
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
        }
    };
    const std::string orders = "XYZ, XZY, YXZ, YZX, ZXY, ZYX";
    refused(R"({"items": ["Cube"], "order": "XYW"})", "rotation order: XYW is not an order, which is one of " + orders);
    refused(R"({"items": ["Cube"], "order": "zxy"})", "rotation order: zxy is not an order, which is one of " + orders);
    refused(R"({"items": ["Cube"]})", "rotation order: an order is named by its axes, one of " + orders);
    refused(R"({"items": ["Cube"], "order": "XYZ"})", "rotation order: everything given turns in XYZ already");
    document->scene()->deselect();
    refused(R"({"order": "ZXY"})", "rotation order: an order is given to items, and none was given");

    BOOST_CHECK(table.run("edit::rotation_order", boost::json::parse(R"({"items": ["Cube"], "order": "ZXY"})").as_object()));
    BOOST_CHECK(cube->order() == v3d::editor::scene::item::Item::Order::ZXY);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    const std::vector<std::string> lines = journal();
    BOOST_REQUIRE_GE(lines.size(), 2U);
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(edit.rotation_order({ items: ["Cube"], order: "ZXY", keep_pose: false }))");
    BOOST_CHECK_EQUAL(lines.back(), "gave 1 item the rotation order ZXY, keeping the angles");
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(cube->order() == v3d::editor::scene::item::Item::Order::XYZ);
    BOOST_REQUIRE(document->redo().has_value());
    BOOST_CHECK(cube->order() == v3d::editor::scene::item::Item::Order::ZXY);
}

/**
 * A key's interpolation is set on the key chosen in the graph editor, which then fills the keys'
 * parameters, or on the keys a script names by items, a path and a frame. Each interpolation is
 * one change, undone and redone. No interpolation, a name that is not one, a frame with no key
 * and no key at all are each refused, and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_key_s_interpolation_takes_its_keys, Edits) {
    using Interpolation = v3d::animation::Curve::Interpolation;
    BOOST_REQUIRE(table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 1})").as_object()));
    BOOST_REQUIRE(table.run("timeline::set", boost::json::parse(R"({"items": ["Cube"], "frame": 24})").as_object()));
    const std::size_t made = document->history()->undoDepth();
    const v3d::editor::scene::Curves before = document->scene()->curves(cube->id());
    // how the curve on a path leaves its key on a frame
    const auto on = [this](const char* path, float frame) {
        for (const v3d::animation::Curve::Key& key : document->scene()->curves(cube->id()).at(path).keys()) {
            if (key.frame == frame) {
                return std::optional<Interpolation>(key.interpolation);
            }
        }
        return std::optional<Interpolation>();
    };
    const auto refused = [this, made, &before](const std::string& given, const std::string& reason) {
        BOOST_TEST_CONTEXT(given) {
            BOOST_CHECK_EQUAL(refusal(table.run("timeline::interpolation", boost::json::parse(given).as_object())), reason);
            BOOST_CHECK(document->scene()->curves(cube->id()) == before);
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
        }
    };
    refused(R"({"items": ["Cube"], "frame": 1})", "interpolation: an interpolation is named, one of step, linear, bezier");
    refused(R"({"interpolation": "cubic", "items": ["Cube"], "frame": 1})", "interpolation: cubic is not an interpolation, which is one of step, linear, bezier");
    refused(R"({"interpolation": "step", "items": ["Cube"], "frame": 5})", "interpolation: Cube has no key on frame 5");
    refused(R"({"interpolation": "step", "items": ["Cube"], "path": "lens.fov", "frame": 1})", "interpolation: Cube's lens.fov has no key on frame 1");
    refused(R"({"interpolation": "step", "items": ["Cube"], "path": "", "frame": 1})", "interpolation: a path names a property, such as translation.x");
    refused(R"({"interpolation": "step"})", "interpolation: no key is chosen in the graph editor, and none was named");

    // the chosen key, one curve's, takes each interpolation, and fills the line that sets it again
    curveKey->choose(v3d::editor::scene::CurveKey{ .item = cube->id(), .path = "translation.x", .frame = 24.0F });
    std::size_t depth = made;
    for (const Interpolation each : { Interpolation::Step, Interpolation::Linear, Interpolation::Bezier }) {
        const std::string named(v3d::editor::command::name(each));
        BOOST_TEST_CONTEXT(named) {
            BOOST_CHECK(table.run("timeline::interpolation", boost::json::object{ { "interpolation", named } }));
            BOOST_CHECK(on("translation.x", 24.0F) == std::optional(each));
            BOOST_CHECK(on("translation.y", 24.0F) == std::optional(Interpolation::Bezier));
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), ++depth);
            const std::vector<std::string> lines = journal();
            BOOST_REQUIRE_GE(lines.size(), 2U);
            BOOST_CHECK_EQUAL(lines[lines.size() - 2],
                R"(timeline.interpolation({ interpolation: ")" + named + R"(", items: ["Cube"], path: "translation.x", frame: 24 }))");
            BOOST_CHECK_EQUAL(lines.back(), "made 1 key " + named);
        }
    }
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(on("translation.x", 24.0F) == std::optional(Interpolation::Linear));
    BOOST_REQUIRE(document->redo().has_value());
    BOOST_CHECK(on("translation.x", 24.0F) == std::optional(Interpolation::Bezier));

    // a key named with no path is every curve's on the frame, and names nothing it was not given
    for (const Interpolation each : { Interpolation::Step, Interpolation::Linear, Interpolation::Bezier }) {
        const std::string named(v3d::editor::command::name(each));
        BOOST_TEST_CONTEXT(named) {
            BOOST_CHECK(table.run("timeline::interpolation", boost::json::object{ { "interpolation", named }, { "items", boost::json::array{ "Cube" } },
                { "frame", 1 } }));
            for (const auto& [path, curve] : document->scene()->curves(cube->id())) {
                BOOST_CHECK(curve.keys()[0].interpolation == each);
                BOOST_CHECK(curve.keys()[1].interpolation == Interpolation::Bezier);
            }
            const std::vector<std::string> lines = journal();
            BOOST_REQUIRE_GE(lines.size(), 2U);
            BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(timeline.interpolation({ interpolation: ")" + named + R"(", items: ["Cube"], frame: 1 }))");
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), ++depth);
        }
    }
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(on("scale.z", 1.0F) == std::optional(Interpolation::Linear));
    BOOST_REQUIRE(document->redo().has_value());
    BOOST_CHECK(on("scale.z", 1.0F) == std::optional(Interpolation::Bezier));

    // keys that have the interpolation already change nothing, which is not a refusal
    BOOST_CHECK(table.run("timeline::interpolation", boost::json::parse(R"({"interpolation": "bezier", "items": ["Cube"], "frame": 1})").as_object()));
    BOOST_CHECK_EQUAL(journal().back(), "every key given is bezier already");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * New keys take the interpolation the user last set, from Set Key and auto key alike. The
 * setting is not a change to the document, and the user's settings keep it for the next run.
 **/
BOOST_FIXTURE_TEST_CASE(new_keys_take_the_user_s_interpolation, Edits) {
    using Interpolation = v3d::animation::Curve::Interpolation;
    settings = boost::make_shared<v3d::engine::Settings>("vertical3d_tests", "command_table", logger);
    if (!settings->path().empty()) {
        boost::filesystem::remove(settings->path());
    }
    BOOST_CHECK_EQUAL(refusal(table.run("timeline::new_key_interpolation", {})),
        "new key interpolation: an interpolation is named, one of step, linear, bezier");
    BOOST_CHECK_EQUAL(refusal(table.run("timeline::new_key_interpolation", boost::json::parse(R"({"interpolation": "cubic"})").as_object())),
        "new key interpolation: cubic is not an interpolation, which is one of step, linear, bezier");

    int frame = 1;
    for (const Interpolation each : { Interpolation::Step, Interpolation::Linear, Interpolation::Bezier }) {
        const std::string named(v3d::editor::command::name(each));
        BOOST_TEST_CONTEXT(named) {
            const std::size_t made = document->history()->undoDepth();
            BOOST_CHECK(table.run("timeline::new_key_interpolation", boost::json::object{ { "interpolation", named } }));
            BOOST_CHECK_EQUAL(journal().back(), "new keys are " + named);
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
            BOOST_CHECK(table.run("timeline::set", boost::json::object{ { "items", boost::json::array{ "Cube" } }, { "frame", frame } }));
            for (const auto& [path, curve] : document->scene()->curves(cube->id())) {
                BOOST_CHECK(curve.keys().back().interpolation == each);
            }
            frame += 10;
        }
    }

    // auto key makes its key in the interpolation too
    BOOST_REQUIRE(table.run("timeline::new_key_interpolation", boost::json::parse(R"({"interpolation": "step"})").as_object()));
    BOOST_REQUIRE(document->autoKey(true).has_value());
    document->goTo(5);
    BOOST_REQUIRE(table.run("transform::place", boost::json::parse(R"({"items": ["Cube"], "translation": [1, 2, 3]})").as_object()));
    const std::vector<v3d::animation::Curve::Key> placed = document->scene()->curves(cube->id()).at("translation.x").keys();
    BOOST_REQUIRE_EQUAL(placed.size(), 4U);
    BOOST_CHECK_EQUAL(placed[1].frame, 5.0F);
    BOOST_CHECK(placed[1].interpolation == Interpolation::Step);

    // the next run reads the setting back, into a document of its own
    if (!settings->path().empty()) {
        settings = boost::make_shared<v3d::engine::Settings>("vertical3d_tests", "command_table", logger);
        BOOST_REQUIRE(settings->load().value_or(false));
        BOOST_CHECK(settings->text(v3d::editor::app::EditCommands::NEW_KEYS) == std::optional<std::string>("step"));
        const boost::shared_ptr<v3d::editor::document::Document> next = boost::make_shared<v3d::editor::document::Document>(logger, project);
        v3d::editor::app::EditCommands({ .reporter = reporter, .places = places, .tools = tools, .document = next, .keys = keys, .curveKey = curveKey,
            .settings = settings }).restore();
        BOOST_CHECK(next->scene()->keying() == Interpolation::Step);
        boost::filesystem::remove(settings->path());
    }
}

/**
 * A placement is set on the items a script names, in the parent's space unless it names the
 * scene's, as one change. A vector of two numbers, a space that is not one, no value and no item
 * are each refused, and nothing changes. A value the item holds already changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_placement_takes_its_items_values_and_space, Edits) {
    const std::size_t made = document->history()->undoDepth();
    const auto refused = [this, made](const std::string& given, const std::string& reason) {
        BOOST_TEST_CONTEXT(given) {
            BOOST_CHECK_EQUAL(refusal(table.run("transform::place", boost::json::parse(given).as_object())), reason);
            BOOST_CHECK(cube->translation() == glm::vec3(0.0F));
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
        }
    };
    refused(R"({"items": ["Cube"], "translation": [1, 2]})", "transform.place: translation is a list of three numbers");
    refused(R"({"items": ["Cube"], "translation": [1, 2, 3], "space": "world"})", "place: world is not a space, which is parent or scene");
    refused(R"({"items": ["Cube"]})", "place: give a translation, a rotation or a scale");
    document->scene()->deselect();
    refused(R"({"translation": [1, 2, 3]})", "place: a placement is set on items, and none was given");

    BOOST_CHECK(table.run("transform::place", boost::json::parse(R"({"items": ["Cube"], "translation": [1, 2, 3], "scale": [2, 2, 2]})").as_object()));
    BOOST_CHECK(cube->translation() == glm::vec3(1.0F, 2.0F, 3.0F));
    BOOST_CHECK(cube->scale() == glm::vec3(2.0F));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    std::vector<std::string> lines = journal();
    BOOST_REQUIRE_GE(lines.size(), 2U);
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(transform.place({ items: ["Cube"], translation: [1, 2, 3], scale: [2, 2, 2], space: "parent" }))");
    BOOST_CHECK_EQUAL(lines.back(), "placed 1 item");

    BOOST_CHECK(table.run("transform::place", boost::json::parse(R"({"items": ["Cube"], "translation": [1, 2, 3], "space": "scene"})").as_object()));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    lines = journal();
    BOOST_CHECK_EQUAL(lines.back(), "everything given stands where the values put it already");

    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(cube->translation() == glm::vec3(0.0F));
    BOOST_CHECK(cube->scale() == glm::vec3(1.0F));
    BOOST_REQUIRE(document->redo().has_value());
    BOOST_CHECK(cube->translation() == glm::vec3(1.0F, 2.0F, 3.0F));
}

/**
 * The timeline takes the range and rate a script gives, as one change, and a value left out is
 * filled from the timeline. Nothing given, and a range that runs backwards, are refused.
 **/
BOOST_FIXTURE_TEST_CASE(the_timeline_takes_a_range_and_a_rate, Edits) {
    const std::size_t made = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refusal(table.run("timeline::range", boost::json::object())), "range: give a start, an end or a rate");
    BOOST_CHECK(!table.run("timeline::range", boost::json::parse(R"({"start": 10, "end": 5})").as_object()));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);

    BOOST_CHECK(table.run("timeline::range", boost::json::parse(R"({"end": 49})").as_object()));
    BOOST_CHECK_EQUAL(document->scene()->timeline().start, 1);
    BOOST_CHECK_EQUAL(document->scene()->timeline().end, 49);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    const std::vector<std::string> lines = journal();
    BOOST_REQUIRE_GE(lines.size(), 2U);
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(timeline.range({ start: 1, end: 49, rate: 24 }))");
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(document->scene()->timeline().end, v3d::editor::scene::Timeline::DEFAULT_END);
}

/**
 * An item a script names, or the one selected, takes the name given, as one change. A name
 * another item has takes the lowest free number after a dot. No name, no item, and an item not
 * in the scene are each refused, and a name the item has already changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_rename_takes_one_item_and_a_name, Edits) {
    const std::size_t made = document->history()->undoDepth();
    const auto refused = [this, made](const std::string& given, const std::string& reason) {
        BOOST_TEST_CONTEXT(given) {
            BOOST_CHECK_EQUAL(refusal(table.run("edit::rename", boost::json::parse(given).as_object())), reason);
            BOOST_CHECK_EQUAL(cube->name(), "Cube");
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
        }
    };
    refused(R"({"item": "Cube"})", "rename: a name is given");
    refused(R"({"item": "Cube", "name": ""})", "rename: a name is given");
    refused(R"({"item": "Sphere", "name": "Body"})", "rename: there is no item called Sphere");
    document->scene()->deselect();
    refused(R"({"name": "Body"})", "rename: one item is renamed, so name it or select it alone");

    BOOST_CHECK(table.run("edit::rename", boost::json::parse(R"({"item": "Cube", "name": "Body"})").as_object()));
    BOOST_CHECK_EQUAL(cube->name(), "Body");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    std::vector<std::string> lines = journal();
    BOOST_REQUIRE_GE(lines.size(), 2U);
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(edit.rename({ item: "Cube", name: "Body" }))");
    BOOST_CHECK_EQUAL(lines.back(), "renamed Cube to Body");
    BOOST_CHECK(table.run("edit::rename", boost::json::parse(R"({"item": "Body", "name": "Body"})").as_object()));
    BOOST_CHECK_EQUAL(journal().back(), "rename: Body has that name already");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);

    // the selected item fills the parameter, and a name taken gets a number
    BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Item> second = document->scene()->named("Cube");
    BOOST_REQUIRE(second);
    BOOST_CHECK(table.run("edit::rename", boost::json::parse(R"({"name": "Body"})").as_object()));
    BOOST_CHECK_EQUAL(second->name(), "Body.001");
    lines = journal();
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(edit.rename({ item: "Cube", name: "Body" }))");

    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(second->name(), "Cube");
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(cube->name(), "Cube");
    BOOST_REQUIRE(document->redo().has_value());
    BOOST_CHECK_EQUAL(cube->name(), "Body");
}

/**
 * A number a curve can drive is set on the items a script names by its path, as one change from
 * what the frame shows, and keyed when auto key is on. A path or a value left out, a path an item
 * does not declare, and a value its lens cannot take are each refused, and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_number_is_set_by_its_path, Edits) {
    BOOST_REQUIRE(table.run("create::perspective::camera", boost::json::parse(
        R"({"translation": [0, 0, -5], "rotation": [0, 0, 0], "fov": 40, "extent": 2, "near": 0.5, "far": 50})").as_object()));
    const std::vector<boost::shared_ptr<v3d::editor::scene::item::Camera>> cameras = document->scene()->selected<v3d::editor::scene::item::Camera>();
    BOOST_REQUIRE_EQUAL(cameras.size(), 1U);
    const boost::shared_ptr<v3d::editor::scene::item::Camera>& camera = cameras[0];
    const std::size_t made = document->history()->undoDepth();
    const auto refused = [this, made, &camera](const std::string& given, const std::string& reason) {
        BOOST_TEST_CONTEXT(given) {
            BOOST_CHECK_EQUAL(refusal(table.run("edit::set", boost::json::parse(given).as_object())), reason);
            BOOST_CHECK_CLOSE(camera->lens().fov, 40.0F, 0.001F);
            BOOST_CHECK(cube->translation() == glm::vec3(0.0F));
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
        }
    };
    const std::string named = camera->name();
    refused(R"({"items": ["Cube"], "value": 2})", "set: a path, such as lens.fov, and a value are given");
    refused(R"({"items": ["Cube"], "path": "translation.y"})", "set: a path, such as lens.fov, and a value are given");
    refused(R"({"items": ["Cube"], "path": "lens.fov", "value": 30})", "set: Cube has no lens.fov");
    refused(R"({"items": [")" + named + R"(", "Cube"], "path": "lens.fov", "value": 30})", "set: Cube has no lens.fov");
    refused(R"({"items": [")" + named + R"("], "path": "lens.fov", "value": -5})", "set: -5 is not a lens.fov " + named + " can take");

    BOOST_CHECK(table.run("edit::set", boost::json::parse(R"({"items": [")" + named + R"("], "path": "lens.fov", "value": 30})").as_object()));
    BOOST_CHECK_CLOSE(camera->lens().fov, 30.0F, 0.001F);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    std::vector<std::string> lines = journal();
    BOOST_REQUIRE_GE(lines.size(), 2U);
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(edit.set({ items: [")" + named + R"("], path: "lens.fov", value: 30 }))");
    BOOST_CHECK_EQUAL(lines.back(), "set lens.fov on 1 item");
    BOOST_CHECK(table.run("edit::set", boost::json::parse(R"({"items": [")" + named + R"("], "path": "lens.fov", "value": 30})").as_object()));
    BOOST_CHECK_EQUAL(journal().back(), "set: everything given holds that lens.fov already");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);

    // one angle is set and the others kept
    BOOST_CHECK(table.run("edit::set", boost::json::parse(R"({"items": ["Cube"], "path": "rotation.y", "value": 90})").as_object()));
    const glm::vec3 facing = cube->rotation() * glm::vec3(0.0F, 0.0F, 1.0F);
    BOOST_CHECK_SMALL(facing.x - 1.0F, 0.0001F);
    BOOST_CHECK_SMALL(facing.z, 0.0001F);
    BOOST_CHECK(cube->translation() == glm::vec3(0.0F));

    // with auto key on, the value is keyed at the current frame
    BOOST_REQUIRE(document->autoKey(true).has_value());
    const int frame = document->scene()->timeline().frame;
    BOOST_CHECK(table.run("edit::set", boost::json::parse(R"({"items": [")" + named + R"("], "path": "lens.fov", "value": 60})").as_object()));
    const std::vector<v3d::animation::Curve::Key> keyed = document->scene()->curves(camera->id()).at("lens.fov").keys();
    BOOST_REQUIRE_EQUAL(keyed.size(), 1U);
    BOOST_CHECK_EQUAL(keyed[0].frame, static_cast<float>(frame));
    BOOST_CHECK_CLOSE(keyed[0].value, 60.0F, 0.001F);

    // undo takes the value and its key back together
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_CLOSE(camera->lens().fov, 30.0F, 0.001F);
    BOOST_CHECK(!document->scene()->curves(camera->id()).contains("lens.fov"));
}

/**
 * The parts a script names move by an offset in their item's own space, as one change: a face
 * moves its loop's vertices and an edge its two, each once. No offset is refused before anything
 * is selected, and an offset of nothing changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(parts_move_by_an_offset_in_their_item_s_own_space, Edits) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(cube)->geometry();
    const auto points = [&mesh]() {
        std::vector<glm::vec3> each;
        each.reserve(mesh->vertexCount());
        for (v3d::brep::Index index = 0; index < mesh->vertexCount(); index++) {
            each.push_back(mesh->vertex(index)->point());
        }
        return each;
    };
    // how many vertices moved by the offset, failing the case for one that moved otherwise
    const auto moved = [&points](const std::vector<glm::vec3>& before, const glm::vec3& offset) {
        const std::vector<glm::vec3> after = points();
        std::size_t count = 0;
        for (std::size_t index = 0; index < before.size(); index++) {
            if (after[index] != before[index]) {
                BOOST_CHECK_SMALL(glm::length(after[index] - before[index] - offset), 1e-6F);
                count++;
            }
        }
        return count;
    };
    // an item scaled up leaves the offset in its own space as given
    BOOST_REQUIRE(document->place({ cube }, { .scale = glm::vec3(2.0F) }).has_value());
    const std::vector<glm::vec3> start = points();
    const std::size_t made = document->history()->undoDepth();

    BOOST_CHECK_EQUAL(refusal(table.run("transform::poly::move", boost::json::parse(R"({"parts": ["Cube.f[2]"]})").as_object())),
        "move: an offset is given as three numbers in the item's own space");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);

    BOOST_CHECK(table.run("transform::poly::move", boost::json::parse(R"({"parts": ["Cube.f[2]"], "offset": [0, 0.5, 0]})").as_object()));
    BOOST_CHECK_EQUAL(moved(start, glm::vec3(0.0F, 0.5F, 0.0F)), 4U);
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Face);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
    const std::vector<std::string> lines = journal();
    BOOST_REQUIRE_GE(lines.size(), 2U);
    BOOST_CHECK_EQUAL(lines[lines.size() - 2], R"(transform.poly.move({ parts: ["Cube.f[2]"], offset: [0, 0.5, 0] }))");
    BOOST_CHECK_EQUAL(lines.back(), "moved the selected parts");

    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(moved(start, glm::vec3(0.0F)), 0U);
    BOOST_CHECK(table.run("transform::poly::move", boost::json::parse(R"({"parts": ["Cube.e[0]"], "offset": [1, 0, 0]})").as_object()));
    BOOST_CHECK_EQUAL(moved(start, glm::vec3(1.0F, 0.0F, 0.0F)), 2U);
    BOOST_CHECK(table.run("transform::poly::move", boost::json::parse(R"({"parts": ["Cube.v[3]"], "offset": [0, 0, 0]})").as_object()));
    BOOST_CHECK_EQUAL(journal().back(), "move: an offset of nothing moves nothing");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made + 1);
}

/**
 * The + on a tabbed area's strip adds a tab of the kind chosen, which the area then shows. A
 * viewport added so starts from the perspective view.
 **/
BOOST_FIXTURE_TEST_CASE(a_tab_of_a_kind_is_added_to_an_area, Table) {
    const boost::shared_ptr<v3d::editor::view::AreaLayout> layout =
        boost::make_shared<v3d::editor::view::AreaLayout>();
    BOOST_REQUIRE(layout->load(boost::json::parse(R"({"root": {"editors": [{"kind": "timeline"}]}})").as_object()));
    v3d::editor::app::Places places;
    places.layout = layout;
    int changes = 0;
    places.areasChanged = [&changes]() { changes++; };
    // the commands it registers call back into it, so it outlives them, as the editor's own does
    const v3d::editor::app::AreaCommands areas(places);
    areas.registerCommands(&table);

    v3d::event::Event add("area::tab::add::graph");
    add.data(static_cast<int>(layout->areas()[0].id));
    BOOST_REQUIRE(commands.invoke(add));
    const std::vector<v3d::editor::view::AreaLayout::Editor>& editors = layout->areas()[0].editors;
    BOOST_REQUIRE_EQUAL(editors.size(), 2U);
    BOOST_CHECK_EQUAL(editors[1].kind, "graph");
    BOOST_CHECK_EQUAL(layout->areas()[0].chosen, 1U);
    BOOST_CHECK_EQUAL(changes, 1);

    v3d::event::Event view("area::tab::add::viewport");
    view.data(static_cast<int>(layout->areas()[0].id));
    BOOST_REQUIRE(commands.invoke(view));
    BOOST_CHECK_EQUAL(v3d::asset::readString(layout->areas()[0].editor().state, "camera").value_or(""), "Perspective");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
