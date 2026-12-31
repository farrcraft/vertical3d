/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/MeshCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/tests/support/CutOut.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::look;

/**
 * The mesh commands, bound into a runtime, over a document of one figure whose slot shows an image
 * of 8 pixels a side, 0.08 units across, painted in its lower left half.
 **/
struct Desk {
    Desk() :
        files("mesh_commands"),
        table(&commands, []() {}),
        scripting(&table),
        meshes({ .reporter = reporter, .document = document, .slots = slots }) {
        files.image("sleeve.png", v3d::editor::test::half(glm::u8vec4(255)));
        meshes.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, files.project);
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        const auto root = v3d::editor::scene::item::as<flat::Joint>(document->scene()->named("root"));
        BOOST_REQUIRE(document->addImages(root, { "sleeve.png" }).has_value());
    }

    const flat::Mesh& mesh() const {
        const auto figure = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Figure"));
        BOOST_REQUIRE(figure);
        return std::get<flat::Mesh>(figure->setup().attachments.front().shape);
    }

    std::string refused(const std::string& name, const boost::json::object& given) {
        const v3d::editor::app::Ran ran = table.run(name, given);
        return ran ? std::string() : ran.error().reason;
    }

    v3d::editor::test::CutOut files;    /**< for its project's directory alone **/
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots = boost::make_shared<v3d::editor::selection::ChosenSlots>();
    v3d::editor::app::rig::MeshCommands meshes;
};

BOOST_AUTO_TEST_SUITE(mesh_commands_test)

/**
 * A script traces an image from its file and edits the mesh. Each line is one entry of the history,
 * which an undo and a redo go over.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_traces_and_edits_a_mesh, Desk) {
    const std::vector<std::string> lines{ "region.trace({ tolerance: 3, padding: 0, speck: 4 })", "region.add_points({ points: [[-0.02, -0.02]] })",
        "region.add_point_on_edge({ edge: [0, 1] })",
        "region.move_points({ points: [5], to: [[-0.021, -0.019]], image_stays: true })", "region.fix_edges({ edges: [5, 0, 5, 3] })",
        "region.release_edges({ edges: [0, 5] })", "region.remove_points({ points: [5] })", "region.trace({ speck: 0, spacing: 0.02 })" };
    // the outline is points 0 to 4, so the point added is 5
    std::vector<std::string> looks{ look(*document->scene()) };
    const std::size_t depth = document->history()->undoDepth();
    for (const std::string& line : lines) {
        BOOST_TEST_CONTEXT(line) {
            const std::size_t before = document->history()->undoDepth();
            scripting.line(line);
            BOOST_REQUIRE_MESSAGE(document->history()->undoDepth() == before + 1, reporter.journal->entries().back().text);
            const std::string after = look(*document->scene());
            std::ignore = document->undo();
            BOOST_CHECK_EQUAL(look(*document->scene()), looks.back());
            std::ignore = document->redo();
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            looks.push_back(after);
        }
    }
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + looks.size() - 1);
    const auto mentions = [this](const std::string& text) {
        return std::ranges::any_of(reporter.journal->entries(), [&text](const v3d::editor::script::Journal::Entry& entry) { return entry.text.contains(text); });
    };
    BOOST_CHECK(mentions("traced the region sleeve as a mesh of "));
    // what a script leaves out is listed as it was filled in
    BOOST_CHECK(mentions("share: 0.5"));
    BOOST_CHECK(mentions("threshold: 0"));
}

BOOST_FIXTURE_TEST_CASE(arguments_that_do_not_agree_are_refused, Desk) {
    using boost::json::array;
    BOOST_CHECK_EQUAL(refused("region::trace", { { "speck", -1 } }), "trace: a speck is of 0 pixels or more");
    BOOST_REQUIRE_EQUAL(refused("region::mesh", {}), "");
    BOOST_CHECK_EQUAL(refused("region::move_points", { { "points", array{ 0, 1, 2 } }, { "to", array{ array{ 0, 0 }, array{ 1, 1 } } } }),
        "move points: there are 3 points and 2 places");
    BOOST_CHECK_EQUAL(refused("region::remove_points", { { "points", array{ -1 } } }), "remove points: the first point is point 0");
    BOOST_CHECK_EQUAL(refused("region::fix_edges", { { "edges", array{ 0, 2, 1 } } }),
        "fix edges: an edge joins two points, and 3 numbers do not make whole edges");
    BOOST_CHECK_EQUAL(refused("region::add_point_on_edge", {}), "add point on edge: an edge is given, as the two points it joins");
    BOOST_CHECK_EQUAL(refused("region::add_points", {}), "add points: there are no points to add");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
