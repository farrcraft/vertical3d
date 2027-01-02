/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/MeshCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/tool/Transform.h>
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
        meshes({ .reporter = reporter, .document = document, .tools = tools }) {
        files.image("sleeve.png", v3d::editor::test::half(glm::u8vec4(255)));
        meshes.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, files.project);
        std::ignore = tools.make(document, reporter.logger, [this](const std::string& reason) { std::ignore = reporter.refuse(reason); });
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        const auto root = v3d::editor::scene::item::as<flat::Joint>(document->scene()->named("root"));
        BOOST_REQUIRE(document->addImages(root, { "sleeve.png" }).has_value());
    }

    const flat::Mesh& mesh() const {
        const auto figure = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Figure"));
        BOOST_REQUIRE(figure);
        return std::get<flat::Mesh>(figure->setup().attachments.front().shape);
    }

    bool checked(const std::string& name) const {
        const auto states = table.checked();
        return std::ranges::any_of(states, [&name](const auto& each) { return each.first == name && each.second; });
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
    v3d::editor::app::Tools tools;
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
        "region.release_edges({ edges: [0, 5] })", "region.draw_edge({ from: 5, to: [-0.03, -0.03] })", "region.draw_edge({ from: 7, edge: [0, 6], share: 0.75 })",
        "region.remove_points({ points: [5, 7, 8] })", "region.trace({ speck: 0, spacing: 0.02 })" };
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
    const std::string ends = "draw edge: the point it starts from is given, with a place inside the mesh or an edge to end on";
    BOOST_CHECK_EQUAL(refused("region::draw_edge", { { "from", 0 } }), ends);
    BOOST_CHECK_EQUAL(refused("region::draw_edge", { { "to", array{ 0, 0 } } }), ends);
    BOOST_CHECK_EQUAL(refused("region::draw_edge", { { "from", 0 }, { "to", array{ 0, 0 } }, { "edge", array{ 0, 1 } } }), ends);
    BOOST_CHECK_EQUAL(refused("region::draw_edge", { { "from", 0 }, { "edge", array{ 0, 1, 1, 2 } } }), "draw edge: an edge is given as the two points it joins");
}

/**
 * A command on points or edges that is given none takes those selected in the views, and the mesh
 * they are of.
 **/
BOOST_FIXTURE_TEST_CASE(a_command_takes_the_selected_points_and_edges, Desk) {
    using boost::json::array;
    using v3d::editor::scene::item::Component;
    BOOST_REQUIRE_EQUAL(refused("region::mesh", { { "points", array{ array{ 0, 0 }, array{ 1, 0 }, array{ 1, 1 }, array{ 0, 1 }, array{ 0.5, 0.5 } } },
        { "triangles", array{ 0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0, 4 } } }), "");
    v3d::editor::scene::Scene& scene = *document->scene();
    const unsigned int figure = scene.named("Figure")->id();
    scene.deselect();
    scene.named("Figure")->selected(true);
    const auto choose = [&](Component kind, const std::vector<v3d::brep::Index>& parts) {
        scene.components().clear();
        scene.components().replace(figure, kind, parts);
    };
    const auto counted = [this]() { return mesh().geometry->vertexCount(); };

    choose(Component::Vertex, { 1, 4 });
    BOOST_CHECK_EQUAL(refused("region::fix_edges", {}), "");
    choose(Component::Edge, {});
    BOOST_CHECK_EQUAL(refused("region::fix_edges", {}), "fix edges: there are no edges to fix");
    // the edge between points 1 and 4, by its number
    const auto ends = v3d::editor::scene::item::flat::outline::endsOf(*mesh().geometry);
    const auto number = static_cast<v3d::brep::Index>(std::ranges::find(ends, v3d::editor::scene::item::flat::outline::Ends{ 1, 4 }) - ends.begin());
    choose(Component::Edge, { number });
    BOOST_CHECK_EQUAL(refused("region::release_edges", {}), "");
    choose(Component::Edge, { number });
    BOOST_CHECK_EQUAL(refused("region::add_point_on_edge", {}), "");
    BOOST_CHECK_EQUAL(counted(), 6U);
    // the point it added is selected
    BOOST_CHECK_EQUAL(refused("region::remove_points", {}), "");
    BOOST_CHECK_EQUAL(counted(), 5U);
    // what the command names comes first, and the parts of a mesh that is not open are not taken
    choose(Component::Vertex, { 4 });
    BOOST_CHECK(!refused("region::remove_points", { { "region", "other" } }).empty());
    BOOST_CHECK(!refused("region::remove_points", { { "points", array{} } }).empty());
    scene.deselect();
    BOOST_CHECK(!refused("region::remove_points", {}).empty());
    BOOST_CHECK_EQUAL(counted(), 5U);
}

/**
 * The tool is turned on to draw or to erase, in place of the others, with the points shown. A mode
 * of the handles turns it off, and so does a mask that shows no point and no edge.
 **/
BOOST_FIXTURE_TEST_CASE(the_mesh_tool_takes_the_place_of_the_others, Desk) {
    using v3d::editor::selection::SelectMask;
    using v3d::editor::tool::MeshEdit;
    tools.drawJoints();
    scripting.line("mesh.draw()");
    BOOST_CHECK(tools.mesh->mode() == MeshEdit::Mode::Draw);
    BOOST_CHECK(!tools.joints->on());
    BOOST_CHECK(!tools.selecting());
    BOOST_CHECK(tools.select->mask() == SelectMask::Vertex);
    BOOST_CHECK(checked("mesh::draw"));
    BOOST_CHECK(!checked("mesh::erase"));
    BOOST_REQUIRE_EQUAL(refused("mesh::erase", {}), "");
    BOOST_CHECK(tools.mesh->mode() == MeshEdit::Mode::Erase);
    tools.selectMask(SelectMask::Edge);
    BOOST_CHECK(tools.mesh->mode() == MeshEdit::Mode::Erase);
    tools.selectMask(SelectMask::Object);
    BOOST_CHECK(tools.selecting());
    const auto off = [this](const auto& turn) {
        tools.editMesh(MeshEdit::Mode::Draw);
        turn();
        BOOST_CHECK(tools.mesh->mode() == MeshEdit::Mode::None);
    };
    off([this]() { tools.transformMode(v3d::editor::tool::Transform::Mode::Translate); });
    off([this]() { tools.drawJoints(); });
    off([this]() { tools.paint(); });
    tools.editMesh(MeshEdit::Mode::Draw);
    BOOST_CHECK(!tools.brush->on());
    off([this]() { BOOST_CHECK(tools.escape()); });
}

/**
 * A trace that is given no settings takes those the properties editor holds, and the journal lists
 * them.
 **/
BOOST_FIXTURE_TEST_CASE(a_trace_takes_the_shared_settings, Desk) {
    tools.meshSettings->tracing = { .outline = { .threshold = 0.25F, .tolerance = 3.0F, .padding = 0, .speck = 4 }, .spacing = 0.02F };
    BOOST_REQUIRE_EQUAL(refused("region::trace", {}), "");
    const auto mentions = [this](const std::string& text) {
        return std::ranges::any_of(reporter.journal->entries(), [&text](const v3d::editor::script::Journal::Entry& entry) { return entry.text.contains(text); });
    };
    for (const char* each : { "threshold: 0.25", "tolerance: 3", "padding: 0", "speck: 4", "spacing: 0.02" }) {
        BOOST_CHECK_MESSAGE(mentions(each), each << " is not listed");
    }
    BOOST_CHECK(!checked("mesh::image_stays"));
    BOOST_CHECK(commands.invoke(v3d::event::Event("mesh::image_stays")));
    BOOST_CHECK(tools.meshSettings->imageStays);
    BOOST_CHECK(checked("mesh::image_stays"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
