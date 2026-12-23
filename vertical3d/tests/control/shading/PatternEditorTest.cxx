/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/tests/Required.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/control/shading/PatternEditor.h>
#include <vertical3d/src/control/shading/PatternGraph.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/render/DisplayColours.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/ShadingBench.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <variant>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::control::shading::PatternEditor;
using v3d::editor::control::shading::PatternGraph;
using v3d::editor::test::ShadingBench;
using v3d::material::test::required;

/**
 * A node's input or output, by the title the node is shown under and its own name.
 **/
struct Socket final {
    std::string node;
    std::string name;
};

/**
 * A link to drag, from an output to an input.
 **/
struct Joined final {
    Socket from;
    Socket to;
};

/**
 * A pattern graph on a bench, drawn over 1200 by 900, with a scene of one material. A noise is in
 * the middle, a position at its left and the surface at its right, with no links.
 **/
struct Editor : ShadingBench {
    Editor() :
        editor({ .document = document, .colours = boost::make_shared<v3d::editor::render::DisplayColours>(),
            .report = [this](const v3d::editor::document::Outcome& outcome) { reported.push_back(outcome); },
            .browse = [this](const boost::filesystem::path&, const std::function<void(const boost::filesystem::path&)>& answered) { answer = answered; },
            .icons = [](const std::string&) { return v3d::ui::Image(); } }, chosen, []() { return false; }) {
        v3d::material::Material made = v3d::material::Material::make("Stone");
        required(made.surface).position = glm::vec2(1.0F, 0.0F);
        made.nodes["grain"] = v3d::material::Node{ .definition = "ND_noise3d_float", .position = glm::vec2(0.0F, 0.0F) };
        made.nodes["where"] = v3d::material::Node{ .definition = "ND_position_vector3", .position = glm::vec2(-1.0F, 0.0F) };
        id = document->scene()->add(made)->id;
        canvas.resize(glm::uvec2(1200, 900));
        panel = [this]() { editor.draw(&layer, 1, glm::vec4(0.0F, 0.0F, 1200.0F, 900.0F)); };
        chosen->choose(id);
        // the graph is centred once its size is known
        frame({});
        frame({});
    }

    const v3d::material::Material& held() const {
        return *document->scene()->material(id);
    }

    std::size_t depth() const {
        return document->history()->undoDepth();
    }

    /**
     * Drag from the output of one node to an input of another. A node's sockets are at its sides:
     * an input's before its name and an output's after it.
     **/
    void join(const Joined& link) {
        const glm::vec2 start = required(under(link.from)) + glm::vec2((static_cast<float>(link.from.name.size()) * 10.0F) + 8.0F, 0.0F);
        const glm::vec2 end = required(under(link.to)) - glm::vec2(12.0F, 0.0F);
        drag(start, end);
        frame({});
    }

    /**
     * Where a socket's name is written: the nearest of that text under its node's title.
     **/
    std::optional<glm::vec2> under(const Socket& socket) const {
        const std::optional<glm::vec2> top = at(socket.node);
        std::optional<glm::vec2> best;
        for (const v3d::ui::typeset::Written& each : written) {
            const glm::vec2 place = each.pen + glm::vec2(0.0F, -4.0F);
            if (top && each.text == socket.name && place.y > top->y && place.x > top->x - 40.0F && (!best || place.x < best->x)) {
                best = place;
            }
        }
        return best;
    }

    PatternEditor editor;
    v3d::material::Id id;
    std::function<void(const boost::filesystem::path&)> answer;
};

BOOST_AUTO_TEST_SUITE(pattern_editor_test)

/**
 * With no material chosen the panel says so. With one, it shows each node by its name with its
 * definition's inputs and outputs, and the surface with the inputs of the lobes patterns feed.
 **/
BOOST_FIXTURE_TEST_CASE(it_shows_the_chosen_materials_nodes, Editor) {
    for (const char* text : { "Surface", "grain", "where", "amplitude", "base_color", "No node is selected" }) {
        BOOST_CHECK_MESSAGE(at(text), text);
    }
    BOOST_CHECK(!at("fuzz_weight"));
    BOOST_REQUIRE(click("All Inputs"));
    BOOST_CHECK(at("fuzz_weight"));
    chosen->choose({});
    frame({});
    BOOST_CHECK(at("No material is chosen"));
}

/**
 * A drag from an output to an input links them, as one change, and one to an input of another type
 * makes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_links_two_nodes, Editor) {
    join({ .from = { .node = "where", .name = "out" }, .to = { .node = "grain", .name = "position" } });
    BOOST_REQUIRE_EQUAL(depth(), 1U);
    BOOST_CHECK(held().nodes.at("grain").inputs.at("position") == v3d::material::Input(v3d::material::Output{ .node = "where" }));
    join({ .from = { .node = "grain", .name = "out" }, .to = { .node = "Surface", .name = "base_weight" } });
    BOOST_REQUIRE_EQUAL(depth(), 2U);
    BOOST_CHECK(required(held().surface).inputs.contains("base_weight"));
    join({ .from = { .node = "grain", .name = "out" }, .to = { .node = "Surface", .name = "base_color" } });
    BOOST_CHECK_EQUAL(depth(), 2U);
    document->history()->undo();
    document->history()->undo();
    BOOST_CHECK(held().nodes.at("grain").inputs.empty());
}

/**
 * Dragging a node moves it as one change, and the others stay. Its inputs are shown once it is
 * selected, where a drag of a number is one change of that node.
 **/
BOOST_FIXTURE_TEST_CASE(a_node_is_moved_and_its_inputs_set, Editor) {
    const glm::vec2 title = required(at("grain"));
    drag(title, title + glm::vec2(100.0F, 200.0F));
    frame({});
    BOOST_REQUIRE_EQUAL(depth(), 1U);
    BOOST_CHECK(held().nodes.at("grain").position == glm::vec2(100.0F, 200.0F) / PatternGraph::UNIT);
    BOOST_CHECK(held().nodes.at("where").position == glm::vec2(-1.0F, 0.0F));
    BOOST_CHECK(at("ND_noise3d_float"));

    // the column writes a field's label after the graph's, since a panel drawn later is over it
    std::optional<glm::vec2> pivot;
    for (const v3d::ui::typeset::Written& each : written) {
        if (each.text == "pivot" && each.pen.x > 1200.0F - 300.0F) {
            pivot = each.pen + glm::vec2(2.0F, -4.0F);
        }
    }
    BOOST_REQUIRE(pivot);
    drag(*pivot, *pivot + glm::vec2(100.0F, 0.0F));
    frame({});
    BOOST_REQUIRE_EQUAL(depth(), 2U);
    BOOST_CHECK_GT(std::get<float>(std::get<v3d::material::Constant>(held().nodes.at("grain").inputs.at("pivot")).value), 0.0F);
}

/**
 * The delete key deletes the selected nodes but not the surface, and is left to a field being typed
 * in. Escape drops the drag under way.
 **/
BOOST_FIXTURE_TEST_CASE(keys_delete_nodes_and_drop_a_drag, Editor) {
    BOOST_CHECK(!editor.remove(2));
    BOOST_REQUIRE(click("Surface"));
    BOOST_CHECK(editor.remove(1));
    BOOST_CHECK_EQUAL(depth(), 0U);
    BOOST_CHECK(held().surface.has_value());

    const glm::vec2 title = required(at("grain"));
    BOOST_CHECK(!editor.cancel(1));
    frame(ShadingBench::input(title, false, false, false));
    frame(ShadingBench::input(title, true, true, false));
    frame(ShadingBench::input(title + glm::vec2(50.0F), true, false, false));
    BOOST_CHECK(editor.cancel(1));
    frame(ShadingBench::input(title + glm::vec2(50.0F), false, false, true));
    BOOST_CHECK_EQUAL(depth(), 0U);

    BOOST_REQUIRE(click("Name", 60.0F));
    BOOST_REQUIRE(layer.typing());
    frame({});
    BOOST_CHECK(!editor.remove(1));
    type("coarse grain");
    BOOST_CHECK(held().nodes.contains("coarse_grain"));
    BOOST_CHECK_EQUAL(depth(), 1U);
    // it is still selected under its new name
    BOOST_CHECK(editor.remove(1));
    BOOST_CHECK_EQUAL(held().nodes.size(), 1U);
}

/**
 * The words typed over the list leave the nodes that have them. A click on one adds it in the
 * middle of the graph and selects it.
 **/
BOOST_FIXTURE_TEST_CASE(a_node_is_added_from_the_list, Editor) {
    BOOST_REQUIRE(click("Add"));
    BOOST_CHECK(at("Displacement"));
    BOOST_CHECK(at("Procedural3d"));
    BOOST_REQUIRE(click("Search"));
    type("vector3 noise3d");
    BOOST_CHECK(!at("Procedural3d"));
    BOOST_REQUIRE(click("noise3d vector3"));
    BOOST_REQUIRE(held().nodes.contains("noise3d"));
    BOOST_CHECK(held().nodes.at("noise3d").position.has_value());
    BOOST_CHECK_EQUAL(depth(), 1U);
    BOOST_REQUIRE(click("Node"));
    BOOST_CHECK(at("ND_noise3d_vector3"));
}

/**
 * Nodes with no position are placed to the left of what reads them. Moving one settles the others
 * where they are shown.
 **/
BOOST_AUTO_TEST_CASE(nodes_with_no_position_are_placed_by_what_reads_them) {
    v3d::material::Material made = v3d::material::Material::make("Bare");
    made.nodes["grain"] = v3d::material::Node{ .definition = "ND_noise3d_float", .inputs = { { "position", v3d::material::Output{ .node = "where" } } } };
    made.nodes["where"] = v3d::material::Node{ .definition = "ND_position_vector3" };
    required(made.surface).inputs["base_weight"] = v3d::material::Output{ .node = "grain" };
    required(made.surface).inputs["base_metalness"] = v3d::material::Output{ .node = "where" };
    PatternGraph graph;
    graph.show(boost::make_shared<const v3d::material::Material>(made), false);
    const auto& nodes = graph.model().nodes;
    BOOST_REQUIRE_EQUAL(nodes.size(), 3U);
    BOOST_CHECK_EQUAL(nodes[0].title, "Surface");
    BOOST_CHECK_LT(nodes[1].position.x, nodes[0].position.x);
    BOOST_CHECK_LT(nodes[2].position.x, nodes[1].position.x);
    BOOST_CHECK_EQUAL(graph.model().links.size(), 3U);
    const auto places = graph.places({ { .node = nodes[1].id, .position = glm::vec2(PatternGraph::UNIT) } });
    BOOST_REQUIRE_EQUAL(places.size(), 3U);
    BOOST_CHECK(places[1].position == glm::vec2(1.0F));
    BOOST_CHECK(places[2].position == nodes[2].position / PatternGraph::UNIT);

    // what a node reads does not read it back, and neither does an input take another type
    BOOST_CHECK(!graph.accepts({ .from = { .node = nodes[1].id, .socket = "out" }, .to = { .node = nodes[1].id, .socket = "pivot" } }));
    BOOST_CHECK(graph.accepts({ .from = { .node = nodes[1].id, .socket = "out" }, .to = { .node = nodes[0].id, .socket = "specular_roughness" } }));
    BOOST_CHECK(!graph.accepts({ .from = { .node = nodes[1].id, .socket = "out" }, .to = { .node = nodes[0].id, .socket = "base_color" } }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
