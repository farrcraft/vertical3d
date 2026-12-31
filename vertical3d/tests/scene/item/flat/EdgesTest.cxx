/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Spot.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Parts.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace command = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace outline = v3d::editor::scene::item::flat::outline;
using v3d::editor::scene::item::Component;
using v3d::editor::scene::item::hasKind;
using v3d::editor::scene::item::holds;
using v3d::editor::test::Puppet;
using Numbers = std::vector<v3d::brep::Index>;

/**
 * A puppet whose torso and wave are meshes of a rectangle cut along one diagonal or the other.
 **/
struct Meshed : Puppet {
    Meshed() {
        mesh("body", "torso", {});
        mesh("arm", "wave", { .points = square(), .triangles = { 0, 1, 2, 0, 2, 3 } });
    }

    static std::vector<glm::vec2> square() {
        return { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } };
    }

    void mesh(const std::string& slot, const std::string& region, const command::Tracing& tracing) const {
        const command::Change::Made made = command::makeMesh({ .scene = scene, .figure = figure, .slot = slot, .region = region }, tracing);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    /** The number of the edge that joins two points of the wave. **/
    static v3d::brep::Index edge(const flat::Setup& setup, const outline::Ends& ends) {
        const std::vector<outline::Ends> all = outline::endsOf(*setup.attachments[1].geometry());
        const auto found = std::ranges::find(all, ends);
        BOOST_REQUIRE(found != all.end());
        return outline::firstEdge(setup, 1) + static_cast<v3d::brep::Index>(found - all.begin());
    }
};

BOOST_AUTO_TEST_SUITE(figure_edges_test)

/**
 * The points and the edges of a figure's meshes are its parts, numbered from one mesh to the next.
 * A figure of regions alone has neither.
 **/
BOOST_AUTO_TEST_CASE(the_parts_of_every_mesh_are_numbered) {
    const Puppet plain;
    BOOST_CHECK(!hasKind(*plain.figure, Component::Vertex));
    BOOST_CHECK(!hasKind(*plain.figure, Component::Edge));
    BOOST_CHECK(!holds(*plain.figure, Component::Edge, 0));

    const Meshed puppet;
    const flat::Setup& setup = puppet.figure->setup();
    BOOST_CHECK(hasKind(*puppet.figure, Component::Vertex));
    BOOST_CHECK(hasKind(*puppet.figure, Component::Edge));
    BOOST_CHECK(!hasKind(*puppet.figure, Component::Face));
    BOOST_CHECK_EQUAL(outline::firstPoint(setup, 1), 4U);
    BOOST_CHECK(outline::pointAt(setup, 6) == std::optional(outline::Spot{ .attachment = 1, .point = 2 }));
    BOOST_CHECK(holds(*puppet.figure, Component::Vertex, 7));
    BOOST_CHECK(!holds(*puppet.figure, Component::Vertex, 8));
    BOOST_CHECK_EQUAL(outline::edgeCount(setup.attachments[1]), 5U);
    BOOST_CHECK_EQUAL(outline::firstEdge(setup, 1), 5U);
    BOOST_CHECK(holds(*puppet.figure, Component::Edge, 9));
    BOOST_CHECK(!holds(*puppet.figure, Component::Edge, 10));
    BOOST_CHECK(!holds(*puppet.figure, Component::Face, 0));

    const v3d::brep::Index diagonal = Meshed::edge(setup, { 0, 2 });
    const std::vector<outline::Edge> found = outline::edgesAt(setup, { diagonal, 10 });
    BOOST_REQUIRE_EQUAL(found.size(), 1U);
    BOOST_CHECK((found.front() == outline::Edge{ .attachment = 1, .ends = { 0, 2 } }));
}

/**
 * An edge is carried to a mesh cut another way by the points it joins, and one that is not there is
 * left out.
 **/
BOOST_AUTO_TEST_CASE(edges_are_carried_by_their_ends) {
    const Meshed first;
    const flat::Setup was = first.figure->setup();
    const Puppet other;
    const command::Change::Made made = command::makeMesh({ .scene = other.scene, .figure = other.figure, .slot = "arm", .region = "wave" },
        { .points = Meshed::square(), .triangles = { 1, 3, 0, 1, 2, 3 } });
    BOOST_REQUIRE(made.has_value());
    (*made)->redo();
    const flat::Setup now = other.figure->setup();
    BOOST_CHECK_EQUAL(outline::firstEdge(now, 1), 0U);
    for (const outline::Ends& ends : { outline::Ends{ 0, 1 }, outline::Ends{ 1, 2 }, outline::Ends{ 2, 3 }, outline::Ends{ 0, 3 } }) {
        const Numbers carried = outline::carried(was, now, { Meshed::edge(was, ends) });
        BOOST_CHECK((carried == Numbers{ Meshed::edge(now, ends) }));
    }
    BOOST_CHECK(outline::carried(was, now, { Meshed::edge(was, { 0, 2 }) }).empty());
    BOOST_CHECK(outline::carried(was, now, { 0 }).empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
