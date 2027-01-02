/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/BrushCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/tests/support/Arms.h>
#include <vertical3d/tests/support/figure/Halves.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::app::Ran;

/**
 * The brush's commands in a table and bound into a runtime, over a document holding the posed strip
 * Arms, which is selected. Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        brush({ .reporter = reporter, .tools = tools, .document = document }) {
        brush.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_brush_commands");
        mesh = v3d::editor::test::arms(document->scene());
        mesh->selected(true);
        std::ignore = tools.make(document, reporter.logger, [this](const std::string& reason) { std::ignore = reporter.refuse(reason); });
    }

    /** The commands that are drawn as chosen, among those the brush has. **/
    std::vector<std::string> chosen() const {
        std::vector<std::string> made;
        for (const auto& [name, on] : table.checked()) {
            if (on) {
                made.push_back(name);
            }
        }
        return made;
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void run(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    /** Why a command refused, or nothing when it did not. **/
    std::string refused(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        return ran ? std::string() : ran.error().reason;
    }

    /** Why painting a stroke at the left end refused, with some arguments given as well. **/
    std::string unpainted(const boost::json::object& more) {
        boost::json::object given{ { "group", "arm.R" }, { "stroke", { { 0, 0, 0 } } }, { "radius", 0.5 } };
        for (const auto& [name, value] : more) {
            given[name] = value;
        }
        return refused("weight::paint", given);
    }

    std::string line() const {
        return table.journal()->entries().at(table.journal()->entries().size() - 2).text;
    }

    /** Every point's weight in every group, in words. **/
    std::string look() const {
        std::ostringstream made;
        for (v3d::brep::Index group = 0; group < mesh->geometry()->groups().size(); group++) {
            made << mesh->geometry()->groups()[group];
            for (v3d::brep::Index point = 0; point < mesh->geometry()->vertexCount(); point++) {
                made << " " << v3d::brep::weight::weightOf(*mesh->geometry(), point, group);
            }
            made << "\n";
        }
        return made.str();
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh;
    v3d::editor::app::rig::BrushCommands brush;
};

BOOST_AUTO_TEST_SUITE(brush_commands_test)

/**
 * Each brush makes the same weights and the same history from the command table and from a script.
 * A stroke of several places is one change.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_paint_the_same) {
    Desk ran;
    Desk scripted;
    const std::vector<boost::json::object> strokes{
        { { "group", "arm.R" }, { "stroke", { { 0, 0, 0 }, { 0.5, 0, 0 }, { 1, 0, 0 } } }, { "radius", 1.25 } },
        { { "group", "arm.R" }, { "stroke", { { 0, 0, 0 } } }, { "radius", 3 }, { "brush", "remove" }, { "strength", 0.25 }, { "falloff", "linear" } },
        { { "group", "arm.L" }, { "stroke", { { 4, 3, 0 } } }, { "radius", 2 }, { "brush", "replace" }, { "weight", 0.75 }, { "falloff", "constant" },
            { "limit", 2 } },
        { { "group", "arm.L" }, { "stroke", { { 2, 1.5, 0 } } }, { "radius", 4 }, { "brush", "smooth" }, { "strength", 1 }, { "through", true } },
        { { "group", "arm.L" }, { "stroke", { { 4, 3, 0 } } }, { "radius", 4 }, { "mirror", "x" }, { "offset", 2 }, { "normalize", false } } };
    std::vector<std::string> looks{ ran.look() };
    for (const boost::json::object& given : strokes) {
        BOOST_TEST_CONTEXT(boost::json::serialize(given)) {
            ran.run("weight::paint", given);
            scripted.scripting.line(ran.line());
            BOOST_CHECK_EQUAL(scripted.look(), ran.look());
            BOOST_CHECK(ran.look() != looks.back());
            looks.push_back(ran.look());
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), looks.size() - 1);
        }
    }
    for (std::size_t state = looks.size() - 1; state > 0; state--) {
        BOOST_CHECK_EQUAL(ran.document->history()->undo()->name(), "paint weights");
        BOOST_CHECK(scripted.document->history()->undo());
        BOOST_CHECK_EQUAL(ran.look(), looks[state - 1]);
        BOOST_CHECK_EQUAL(scripted.look(), looks[state - 1]);
    }
}

/**
 * What a stroke leaves out is filled: the selected mesh, the group the views show, and a brush that
 * adds half with a smooth falloff.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_paints_the_group_the_views_show, Desk) {
    const boost::json::object stroke{ { "stroke", { { 0, 0, 0 } } }, { "radius", 0.5 } };
    BOOST_CHECK_EQUAL(refused("weight::paint", stroke), "paint weights: Arms has several weight groups. Name one");
    const std::size_t depth = document->history()->undoDepth();
    run("view::weights", { { "group", "arm.R" }, { "limit", 2 } });
    BOOST_CHECK_EQUAL(tools.weights->group, "arm.R");
    BOOST_CHECK_EQUAL(tools.weights->limit, 2U);
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "the views that show weights show those in arm.R, and mark a point in more than 2 groups");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    run("weight::paint", stroke);
    BOOST_CHECK_EQUAL(line(),
        R"(weight.paint({ item: "Arms", group: "arm.R", stroke: [[0, 0, 0]], brush: "add", radius: 0.5, strength: 0.5, falloff: "smooth" }))");
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "painted 1 vertex of Arms in arm.R");

    // each setting stays when the other alone is given
    run("view::weights", { { "limit", 0 } });
    BOOST_CHECK_EQUAL(tools.weights->group, "arm.R");
    run("view::weights", { { "group", "" } });
    BOOST_CHECK_EQUAL(tools.weights->limit, 0U);
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "no weight group is chosen");
}

/**
 * The views can be told to show a group that only a mesh of a figure has.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_of_a_figures_mesh_can_be_shown, Desk) {
    namespace figure = v3d::editor::command::figure;
    const v3d::editor::test::Puppet puppet(document->scene());
    BOOST_CHECK_EQUAL(refused("view::weights", { { "group", "arm" } }), "show weights: no mesh has a weight group called arm");
    const figure::Change::Subject torso{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
    const auto done = [](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    done(figure::makeMesh(torso, {}));
    done(figure::bindRegion(torso, { puppet.arm }));
    run("view::weights", { { "group", "arm" } });
    BOOST_CHECK_EQUAL(tools.weights->group, "arm");
    BOOST_CHECK_EQUAL(refused("view::weights", { { "group", "tail" } }), "show weights: no mesh has a weight group called tail");
}

/**
 * With nothing named, a stroke paints the mesh of the chosen slot, or the only one on the selected
 * joint. The line the journal lists for it paints the same. An undo puts back the whole figure.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_paints_a_figures_mesh, Desk) {
    namespace figure = v3d::editor::command::figure;
    const v3d::editor::test::Puppet puppet(document->scene());
    const figure::Change::Subject torso{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
    const auto done = [](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    done(figure::makeMesh(torso, {}));
    done(figure::bindRegion(torso, { puppet.body, puppet.arm }));
    const std::string look = this->look();
    const auto before = puppet.figure->setup();
    const boost::json::object stroke{ { "stroke", { { 0.15, 0.3, 0 } } }, { "radius", 0.1 }, { "strength", 0.25 } };
    const auto choose = [this, &puppet]() { tools.slots->click(document->scene().get(), { .slot = puppet.figure->setup().slots[1].id }, false); };

    choose();
    BOOST_CHECK_EQUAL(refused("weight::paint", stroke), "paint weights: torso has several weight groups. Name one");
    run("view::weights", { { "group", "arm" } });
    run("weight::paint", stroke);
    BOOST_CHECK_MESSAGE(line().contains(R"(slot: "body", region: "torso", group: "arm", stroke: [[0.15, 0.3, 0]], brush: "add")"), line());
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "painted 1 point of torso in arm");
    const auto weights = [&puppet]() {
        const v3d::brep::BRep& geometry = *puppet.figure->setup().attachments.front().geometry();
        std::vector<float> all;
        all.reserve(geometry.vertexCount());
        for (v3d::brep::Index point = 0; point < geometry.vertexCount(); point++) {
            all.push_back(v3d::brep::weight::weightOf(geometry, point, v3d::brep::weight::groupNamed(geometry, "arm").value()));
        }
        return all;
    };
    const std::vector<float> after = weights();
    BOOST_CHECK(puppet.figure->setup() != before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
    const std::string listed = line();
    BOOST_REQUIRE(document->history()->undo());
    BOOST_CHECK(puppet.figure->setup() == before);
    document->scene()->deselect();
    scripting.line(listed);
    BOOST_TEST(weights() == after, boost::test_tools::per_element());
    BOOST_REQUIRE(document->history()->undo());

    // the slot is found by its joint, as the brush finds it
    tools.slots->clear();
    puppet.body->selected(true);
    run("weight::paint", stroke);
    BOOST_TEST(weights() == after, boost::test_tools::per_element());
    BOOST_REQUIRE(document->history()->undo());

    const auto on = [&stroke](const std::string& name, const std::string& value) {
        boost::json::object given = stroke;
        given[name] = value;
        return given;
    };
    run("view::weights", { { "group", "arm.R" } });
    BOOST_CHECK_EQUAL(refused("weight::paint", on("slot", "body")), "paint weights: torso has no weight group called arm.R. Name one");
    BOOST_CHECK_EQUAL(refused("weight::paint", on("slot", "arm")), "paint weights: wave is a region and not a mesh");
    boost::json::object both = on("slot", "body");
    both["item"] = "Arms";
    BOOST_CHECK_EQUAL(refused("weight::paint", both), "paint weights: a mesh item is named, and so is a mesh of a figure. Name one");
    boost::json::object far = on("slot", "body");
    far["group"] = "arm";
    far["stroke"] = boost::json::array{ { 9, 9, 0 }, { 9, 9, 1 } };
    BOOST_CHECK_EQUAL(refused("weight::paint", far), "paint weights: the stroke reaches no point of torso");
    choose();
    mesh->selected(true);
    BOOST_CHECK_EQUAL(refused("weight::paint", stroke),
        "paint weights: the mesh Arms and a slot of a figure are both selected. Name the item or the figure");
    BOOST_CHECK(puppet.figure->setup() == before);
    BOOST_CHECK_EQUAL(this->look(), look);
}

/**
 * A stroke that cannot be painted says why, and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_that_cannot_be_painted_is_refused, Desk) {
    const std::string look = this->look();
    BOOST_CHECK_EQUAL(refused("weight::paint", { { "radius", 1 } }), "paint weights: the places of the stroke are given");
    BOOST_CHECK_EQUAL(refused("weight::paint", { { "stroke", { { 0, 0, 0 } } } }), "paint weights: the radius of the brush is given");
    BOOST_CHECK_EQUAL(refused("weight::paint", { { "stroke", { { 0, 0 } } }, { "radius", 1 } }), "weight.paint: stroke is a list of lists of three numbers");
    BOOST_CHECK_EQUAL(unpainted({ { "stroke", boost::json::array() } }), "paint weights: a stroke has at least one place");
    BOOST_CHECK_EQUAL(unpainted({ { "stroke", { { 0, 9, 0 } } } }), "paint weights: the stroke reaches no vertex of Arms");
    BOOST_CHECK_EQUAL(unpainted({ { "radius", 0 } }), "paint weights: the radius of a brush is a number above 0");
    BOOST_CHECK_EQUAL(unpainted({ { "strength", 2 } }), "paint weights: the strength of a brush is from 0 to 1");
    BOOST_CHECK_EQUAL(unpainted({ { "brush", "spray" } }), "paint weights: spray is not a brush, which is add, remove, replace or smooth");
    BOOST_CHECK_EQUAL(unpainted({ { "falloff", "flat" } }), "paint weights: flat is not a falloff, which is smooth, linear or constant");
    BOOST_CHECK_EQUAL(unpainted({ { "mirror", "w" } }), "paint weights: w is not an axis, which is x, y or z");
    BOOST_CHECK_EQUAL(unpainted({ { "limit", 0 } }), "paint weights: the limit is at least 1");
    BOOST_CHECK_EQUAL(unpainted({ { "group", "tail" } }), "paint weights: Arms has no weight group called tail");
    BOOST_CHECK_EQUAL(unpainted({ { "eye", { 0, 0, 1 } }, { "toward", { 0, 0, 1 } } }),
        "paint weights: a stroke is seen from an eye or toward a direction, and not both");
    BOOST_CHECK_EQUAL(unpainted({ { "toward", { 0, 0, 0 } } }), "paint weights: the direction toward the eye has a length");
    BOOST_CHECK(unpainted({ { "toward", { 0, 0, 1 } } }).empty() != unpainted({ { "toward", { 0, 0, -1 } } }).empty());
    BOOST_REQUIRE(document->history()->undo());
    BOOST_CHECK_EQUAL(refused("view::weights", {}), "show weights: a group or a limit is given");
    BOOST_CHECK_EQUAL(refused("view::weights", { { "limit", -1 } }), "show weights: the limit is 0 or more");
    BOOST_CHECK_EQUAL(refused("view::weights", { { "group", "tail" } }), "show weights: no mesh has a weight group called tail");
    mesh->selected(false);
    BOOST_CHECK_EQUAL(unpainted({}), "paint weights: a weight is one mesh's, so name the item or select it alone");
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
}

/**
 * Choosing a brush turns it on, in place of a manipulator and a latched camera move. The history
 * does not hold it.
 **/
BOOST_FIXTURE_TEST_CASE(a_chosen_brush_is_on, Desk) {
    using v3d::editor::tool::CameraControl;
    using v3d::editor::tool::Transform;
    BOOST_CHECK(chosen().empty());
    tools.transform->mode(Transform::Mode::Translate);
    tools.camera->latch(CameraControl::CAMERA_MODE_DOLLY);
    run("brush::on", {});
    BOOST_CHECK(tools.brush->on());
    BOOST_CHECK(tools.weights->brushing);
    BOOST_CHECK(tools.transform->mode() == Transform::Mode::None);
    BOOST_CHECK(tools.camera->latched() == CameraControl::CAMERA_MODE_NONE);
    BOOST_CHECK((chosen() == std::vector<std::string>{ "brush::on", "brush::add" }));
    tools.brush->on(false);
    run("brush::smooth", {});
    BOOST_CHECK((chosen() == std::vector<std::string>{ "brush::on", "brush::smooth" }));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
}

/**
 * A setting that is left out stays as it is. No axis and a limit of 0 take the mirror and the limit
 * away. The keys' commands step the radius and the strength.
 **/
BOOST_FIXTURE_TEST_CASE(the_brush_is_set_by_name, Desk) {
    run("brush::set", { { "brush", "replace" }, { "radius", 0.75 }, { "strength", 0.25 }, { "falloff", "linear" }, { "weight", 0.5 }, { "through", true },
        { "mirror", "x" }, { "offset", 2 }, { "locked", { "arm.L" } }, { "limit", 3 }, { "normalize", false } });
    run("brush::set", { { "strength", 0.5 } });
    const v3d::editor::command::weight::Painting set = tools.brush->painting();
    BOOST_CHECK(set.brush.kind == v3d::brep::weight::brush::Brush::Kind::Replace);
    BOOST_CHECK(set.brush.falloff == v3d::brep::weight::brush::Brush::Falloff::Linear);
    BOOST_CHECK_EQUAL(set.brush.radius, 0.75F);
    BOOST_CHECK_EQUAL(set.brush.strength, 0.5F);
    BOOST_CHECK_EQUAL(set.brush.weight, 0.5F);
    BOOST_CHECK(set.brush.through);
    BOOST_CHECK(set.mirror.has_value());
    BOOST_CHECK((set.locked == std::vector<std::string>{ "arm.L" }));
    BOOST_CHECK(set.limit == std::optional<std::size_t>(3));
    BOOST_CHECK(!set.whole);
    BOOST_CHECK(!tools.brush->on());
    run("brush::set", { { "mirror", "" }, { "limit", 0 }, { "locked", boost::json::array() } });
    BOOST_CHECK(!tools.brush->painting().mirror.has_value());
    BOOST_CHECK(!tools.brush->painting().limit.has_value());
    BOOST_CHECK(tools.brush->painting().locked.empty());

    BOOST_CHECK_EQUAL(refused("brush::set", { { "brush", "spray" } }), "set brush: spray is not a brush, which is add, remove, replace or smooth");
    BOOST_CHECK_EQUAL(refused("brush::set", { { "radius", 0 } }), "set brush: the radius of a brush is a number above 0");
    BOOST_CHECK_EQUAL(refused("brush::set", { { "limit", -1 } }), "set brush: the limit is 0 or more");
    BOOST_CHECK_EQUAL(tools.brush->painting().brush.radius, 0.75F);

    BOOST_CHECK(commands.invoke(v3d::event::Event("brush::larger")));
    BOOST_CHECK_EQUAL(tools.brush->painting().brush.radius, 0.9375F);
    BOOST_CHECK(commands.invoke(v3d::event::Event("brush::smaller")));
    BOOST_CHECK_EQUAL(tools.brush->painting().brush.radius, 0.75F);
    BOOST_CHECK(commands.invoke(v3d::event::Event("brush::stronger")));
    BOOST_CHECK_CLOSE(tools.brush->painting().brush.strength, 0.6F, 0.01F);
    BOOST_CHECK(commands.invoke(v3d::event::Event("brush::weaker")));
    BOOST_CHECK_CLOSE(tools.brush->painting().brush.strength, 0.5F, 0.01F);
}

/**
 * A script's stroke paints both meshes of a weld, as one change. The line the journal lists paints
 * the same.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_paints_both_meshes_of_a_weld, Desk) {
    const v3d::editor::test::Halves halves(document->scene());
    halves.welded();
    document->scene()->deselect();
    const auto before = halves.figure->setup();
    scripting.line("weight.paint({ figure: '" + halves.figure->name() + "', slot: 'body', region: 'torso', group: 'body', stroke: [[1, 0, 0]], radius: 0.8 })");
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "painted 4 points of torso and 2 points of wave in body");
    const auto after = halves.figure->setup();
    BOOST_CHECK_GT(halves.on("wave", 2, halves.body), 0.0F);
    BOOST_REQUIRE_EQUAL(document->history()->undoDepth(), 1U);
    const std::string listed = line();
    BOOST_REQUIRE(document->history()->undo());
    BOOST_CHECK(halves.figure->setup() == before);
    scripting.line(listed);
    for (const std::string each : { "torso", "wave" }) {
        const auto held = std::ranges::find(after.attachments, each, &v3d::editor::scene::item::flat::Attachment::name);
        BOOST_CHECK(halves.geometry(each).attributes() == held->geometry()->attributes());
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
