/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/ui/Immediate.h>
#include <api/ui/graph/Graph.h>
#include <api/ui/tests/support/Layer.h>

#include <set>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::ui::graph {
namespace {

using layer::hold;
using layer::hover;
using layer::press;
using layer::release;

/**
 * A graph of an image into a mix, with a second mix beside them, drawn from the canvas's corner.
 *
 * At a scale of 1 a title is 22 pixels tall and a row 18. A node is as wide as its sockets' names
 * at 10 pixels a character and 4 paddings of 6, and no less than 6 lines.
 **/
struct Fixture {
    Fixture() :
        ui(layer::build(&written)) {
        canvas.resize(glm::uvec2(800, 600));
        model.nodes = {
            { .id = 1, .title = "image", .position = { 20.0F, 20.0F }, .inputs = { { .name = "file", .colour = {} } }, .outputs = { { .name = "out", .colour = {} } } },
            { .id = 2, .title = "mix", .position = { 220.0F, 20.0F }, .inputs = { { .name = "fg", .colour = {} }, { .name = "bg", .colour = {} } },
                .outputs = { { .name = "out", .colour = {} } } },
            { .id = 3, .title = "mix", .position = { 220.0F, 220.0F }, .inputs = { { .name = "fg", .colour = {} }, { .name = "bg", .colour = {} } },
                .outputs = { { .name = "out", .colour = {} } } }
        };
        look.height = 600.0F;
    }

    /** Draw a frame, and make the edits it returns, as an app does. **/
    Graph::Edits frame(const v3d::ui::Immediate::Input& input) {
        Graph::Edits edits;
        canvas.clear();
        written.clear();
        layer::frame(&ui, &canvas, input, [&]() { edits = graph.draw(&ui, "graph", model, look); });
        for (const Graph::Move& move : edits.moved) {
            for (Graph::Node& node : model.nodes) {
                node.position = node.id == move.node ? move.position : node.position;
            }
        }
        for (const Graph::Link& link : edits.unlinked) {
            BOOST_CHECK_EQUAL(std::erase(model.links, link), 1U);
        }
        if (edits.linked) {
            model.links.push_back(*edits.linked);
        }
        return edits;
    }

    /** A whole drag, and what its last frame returned. **/
    Graph::Edits drag(const glm::vec2& from, const glm::vec2& to) {  // NOLINT(bugprone-easily-swappable-parameters) - from, then to
        frame(hover(from));
        frame(press(from));
        const Graph::Edits during = frame(hold(to));
        BOOST_CHECK(during.moved.empty() && during.unlinked.empty() && !during.linked);
        return frame(release(to));
    }

    void click(const glm::vec2& at) {
        frame(hover(at));
        frame(press(at));
        frame(release(at));
    }

    static Graph::Link link(Graph::NodeId from, Graph::NodeId to, const std::string& input) {
        return { .from = { .node = from, .socket = "out" }, .to = { .node = to, .socket = input } };
    }

    // the image is 108 pixels wide, the least a node is, and so are the mixes
    static constexpr glm::vec2 imageOut{ 128.0F, 51.0F };
    static constexpr glm::vec2 upperFg{ 220.0F, 51.0F };
    static constexpr glm::vec2 upperBg{ 220.0F, 69.0F };
    static constexpr glm::vec2 upperOut{ 328.0F, 51.0F };
    static constexpr glm::vec2 lowerFg{ 220.0F, 251.0F };
    static constexpr glm::vec2 lowerOut{ 328.0F, 251.0F };
    static constexpr glm::vec2 imageTitle{ 70.0F, 30.0F };
    static constexpr glm::vec2 upperTitle{ 270.0F, 30.0F };
    static constexpr glm::vec2 nothing{ 600.0F, 400.0F };

    std::vector<layer::Written> written;
    v3d::render::realtime::canvas::Canvas canvas;
    v3d::ui::Immediate ui;
    Graph graph;
    Graph::Model model;
    Graph::Look look;
};

BOOST_FIXTURE_TEST_SUITE(graph_test, Fixture)

/**
 * A node is drawn with its title and the names of its sockets.
 **/
BOOST_AUTO_TEST_CASE(a_node_shows_its_title_and_sockets) {
    frame(hover(nothing));
    for (const char* name : { "image", "mix", "file", "fg", "bg", "out" }) {
        BOOST_CHECK(layer::wrote(written, name));
    }
    BOOST_CHECK(!canvas.empty());
}

/**
 * A drag from an output to an input links them, from either end, once it is let go.
 **/
BOOST_AUTO_TEST_CASE(a_drag_between_sockets_makes_a_link) {
    drag(imageOut, upperFg);
    BOOST_REQUIRE_EQUAL(model.links.size(), 1U);
    BOOST_CHECK(model.links[0] == link(1, 2, "fg"));

    drag(upperBg, imageOut);
    BOOST_REQUIRE_EQUAL(model.links.size(), 2U);
    BOOST_CHECK(model.links[1] == link(1, 2, "bg"));
    // neither moved a node nor selected one
    BOOST_CHECK(graph.selection().empty());
    BOOST_CHECK(model.nodes[0].position == glm::vec2(20.0F, 20.0F));
}

/**
 * A link's end dragged off its input and let go over nothing removes it, and over another input
 * moves it there. A click on the input leaves it.
 **/
BOOST_AUTO_TEST_CASE(a_link_is_taken_off_its_input) {
    model.links = { link(1, 2, "fg") };
    click(upperFg);
    BOOST_CHECK_EQUAL(model.links.size(), 1U);

    const Graph::Edits moved = drag(upperFg, lowerFg);
    BOOST_CHECK_EQUAL(moved.unlinked.size(), 1U);
    BOOST_REQUIRE_EQUAL(model.links.size(), 1U);
    BOOST_CHECK(model.links[0] == link(1, 3, "fg"));

    drag(lowerFg, nothing);
    BOOST_CHECK(model.links.empty());
}

/**
 * An input holds one link, so a second takes the first's place, and an output holds several.
 **/
BOOST_AUTO_TEST_CASE(a_link_takes_the_place_of_the_inputs_last) {
    model.links = { link(1, 2, "fg") };
    const Graph::Edits edits = drag(lowerOut, upperFg);
    BOOST_REQUIRE_EQUAL(edits.unlinked.size(), 1U);
    BOOST_CHECK(edits.unlinked[0] == link(1, 2, "fg"));
    BOOST_REQUIRE_EQUAL(model.links.size(), 1U);
    BOOST_CHECK(model.links[0] == link(3, 2, "fg"));

    drag(lowerOut, upperBg);
    BOOST_CHECK_EQUAL(model.links.size(), 2U);
    // the same link again is no edit
    const Graph::Edits again = drag(lowerOut, upperBg);
    BOOST_CHECK(!again.linked && again.unlinked.empty());
}

/**
 * An output does not link to an output or to its own node, and nothing the caller refuses is
 * linked. A link dropped on such a socket stays where it was.
 **/
BOOST_AUTO_TEST_CASE(a_link_that_cannot_be_made_is_not) {
    drag(imageOut, upperOut);
    drag(upperOut, upperFg);
    BOOST_CHECK(model.links.empty());

    model.links = { link(1, 2, "fg") };
    look.accepts = [](const Graph::Link& made) { return made.to.socket != "bg"; };
    drag(upperFg, upperBg);
    drag(imageOut, upperBg);
    BOOST_REQUIRE_EQUAL(model.links.size(), 1U);
    BOOST_CHECK(model.links[0] == link(1, 2, "fg"));
}

/**
 * A click selects one node, one that extends adds and removes, and a click on nothing selects
 * none.
 **/
BOOST_AUTO_TEST_CASE(a_click_selects_a_node) {
    click(imageTitle);
    BOOST_CHECK(graph.selection() == std::set<Graph::NodeId>{ 1 });
    click(upperTitle);
    BOOST_CHECK(graph.selection() == std::set<Graph::NodeId>{ 2 });

    look.extend = true;
    click(imageTitle);
    BOOST_CHECK((graph.selection() == std::set<Graph::NodeId>{ 1, 2 }));
    click(upperTitle);
    BOOST_CHECK(graph.selection() == std::set<Graph::NodeId>{ 1 });

    look.extend = false;
    graph.select({ 1, 2 });
    click(imageTitle);
    BOOST_CHECK(graph.selection() == std::set<Graph::NodeId>{ 1 });
    click(nothing);
    BOOST_CHECK(graph.selection().empty());

    // a node that leaves the graph leaves the selection
    graph.select({ 3 });
    model.nodes.pop_back();
    BOOST_CHECK(frame(hover(nothing)).selected);
    BOOST_CHECK(graph.selection().empty());
}

/**
 * Dragging a node moves the whole selection, as one edit when it is let go. The node is drawn at
 * the cursor on every frame of the drag, the last included.
 **/
BOOST_AUTO_TEST_CASE(a_drag_moves_the_selection) {
    graph.select({ 1, 3 });
    frame(hover(nothing));
    const glm::vec2 title = written[0].pen;
    const glm::vec2 by(40.0F, 25.0F);
    frame(hover(imageTitle));
    frame(press(imageTitle));
    frame(hold(imageTitle + by));
    BOOST_CHECK(written[0].pen == title + by);
    const Graph::Edits edits = frame(release(imageTitle + by));
    BOOST_CHECK(written[0].pen == title + by);
    BOOST_CHECK_EQUAL(edits.moved.size(), 2U);
    BOOST_CHECK(model.nodes[0].position == glm::vec2(60.0F, 45.0F));
    BOOST_CHECK(model.nodes[1].position == glm::vec2(220.0F, 20.0F));
    BOOST_CHECK(model.nodes[2].position == glm::vec2(260.0F, 245.0F));
    frame(hover(nothing));
    BOOST_CHECK(written[0].pen == title + by);
}

/**
 * Dragging where there is no node pans, keeping the selection, and the wheel pans down.
 **/
BOOST_AUTO_TEST_CASE(a_drag_over_nothing_pans) {
    graph.select({ 1 });
    const Graph::Edits edits = drag(nothing, nothing + glm::vec2(-50.0F, -30.0F));
    BOOST_CHECK(edits.moved.empty());
    BOOST_CHECK(graph.pan() == glm::vec2(50.0F, 30.0F));
    BOOST_CHECK(graph.selection() == std::set<Graph::NodeId>{ 1 });

    frame(hover(nothing));
    frame(layer::wheel(nothing, -1.0F));
    BOOST_CHECK(graph.pan() == glm::vec2(50.0F, 84.0F));
}

/**
 * A cancelled drag changes nothing, and nothing more happens until the next press.
 **/
BOOST_AUTO_TEST_CASE(a_cancelled_drag_changes_nothing) {
    frame(hover(imageTitle));
    frame(press(imageTitle));
    frame(hold(imageTitle + glm::vec2(80.0F)));
    BOOST_CHECK(graph.cancel());
    frame(hold(imageTitle + glm::vec2(90.0F)));
    BOOST_CHECK(frame(release(imageTitle + glm::vec2(90.0F))).moved.empty());

    frame(hover(nothing));
    frame(press(nothing));
    frame(hold(nothing + glm::vec2(80.0F)));
    BOOST_CHECK(graph.cancel());
    BOOST_CHECK(graph.pan() == glm::vec2(0.0F));
    BOOST_CHECK(!graph.cancel());
}

/**
 * At twice the scale a node is drawn at twice its position, and a drag moves it half as far in
 * the graph as on the canvas. Centring puts the nodes in the middle.
 **/
BOOST_AUTO_TEST_CASE(positions_do_not_depend_on_the_scale) {
    ui.scale(2.0F);
    frame(hover(nothing));
    BOOST_CHECK(layer::wrote(written, "image"));
    // the title is 44 pixels tall, from 40 pixels in
    drag(glm::vec2(100.0F, 60.0F), glm::vec2(140.0F, 80.0F));
    BOOST_CHECK(model.nodes[0].position == glm::vec2(40.0F, 30.0F));

    model.nodes.resize(1);
    model.nodes[0].position = glm::vec2(5000.0F, -900.0F);
    graph.centre();
    frame(hover(nothing));
    const glm::vec2 middle = (model.nodes[0].position - graph.pan()) * 2.0F;
    BOOST_CHECK(middle.x > 200.0F && middle.x < 400.0F);
    BOOST_CHECK(middle.y > 200.0F && middle.y < 300.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::ui::graph
