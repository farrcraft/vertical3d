/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/BrushCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/tests/support/Arms.h>

#include <cstddef>
#include <sstream>
#include <string>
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

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
