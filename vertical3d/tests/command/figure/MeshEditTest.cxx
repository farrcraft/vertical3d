/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/tests/support/figure/MeshBench.h>

#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace mesh = v3d::editor::command::figure::mesh;
namespace rig = v3d::animation::rig;
using v3d::brep::Index;
using v3d::brep::weight::Influences;
using v3d::editor::scene::item::flat::outline::Ends;

/**
 * Two meshes, each a unit square, points 0 to 3, with point 4 in its middle. The arm's points come
 * after the body's five in the figure, and are weighed to both joints. The body's slot has a glove
 * linked to the arm's mesh.
 **/
struct Bench : v3d::editor::test::MeshBench {
    Bench() {
        const figure::Tracing square{ .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F }, { 0.5F, 0.5F } },
            .uvs = { { 0.0F, 0.0F }, { 0.5F, 0.0F }, { 0.5F, 0.5F }, { 0.0F, 0.5F }, { 0.25F, 0.25F } }, .triangles = { 0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0, 4 } };
        run(figure::makeMesh(subject("body", "torso"), square));
        run(figure::makeMesh(subject("arm", "wave"), square));
        run(figure::bindRegion(subject("arm", "wave"), { body, arm }));
        run(figure::weighRegion(subject("arm", "wave"), { .points = { 1, 2 }, .joint = arm, .weight = 0.25F }));
        run(figure::linkMesh(subject("arm", "wave"), {}, { .slot = "arm", .name = "glove" }));
    }

    figure::Change::Subject wave() const {
        return subject("arm", "wave");
    }

    std::vector<Influences> weights() const {
        return *geometry("wave").attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    }

    /**
     * The two points of each fixed edge of the arm's mesh.
     **/
    std::set<Ends> fixed() const {
        const std::vector<Ends> ends = v3d::editor::scene::item::flat::outline::endsOf(geometry("wave"));
        const std::vector<bool>* const marks = geometry("wave").attributes().values<bool>(v3d::brep::flat::FIXED);
        std::set<Ends> found;
        for (std::size_t each = 0; marks != nullptr && each < ends.size(); each++) {
            if ((*marks)[each]) {
                found.insert(ends[each]);
            }
        }
        return found;
    }

    /**
     * How many points the engine draws of the glove.
     **/
    std::size_t gloved() {
        v3d::editor::scene::item::flat::Setup setup = figure->setup();
        setup.slots.front().shows = "glove";
        BOOST_REQUIRE(scene->setup(figure->id(), setup).has_value());
        const v3d::editor::scene::figure::Rigs::Made made = rigs.of(*scene, *figure);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        std::vector<rig::Part> parts;
        rig::parts((*made)->rig, (*made)->pose(*scene, scene->evaluate()), 0, &parts);
        const auto found = std::ranges::find_if(parts, [&](const rig::Part& each) { return (*made)->rig.slots[each.slot].name == "arm"; });
        BOOST_REQUIRE(found != parts.end());
        return found->positions.size();
    }

    v3d::editor::scene::figure::Rigs rigs;
};

bool near(const glm::vec2& actual, const glm::vec2& expected) {
    return glm::distance(actual, expected) < 1.0e-5F;
}

BOOST_AUTO_TEST_SUITE(figure_mesh_edit_test)

/**
 * Points added are the ones selected, by the numbers the figure gives them, and an undo selects
 * what was. The others keep their weights, and the linked mesh has the new points too.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_added_and_selected, Bench) {
    const std::vector<Influences> before = weights();
    select({ 2, 6 });
    BOOST_CHECK_EQUAL(run(mesh::addPoints(wave(), { { 0.5F, 0.25F }, { 0.5F, 0.75F } })), "added 2 points to the mesh wave");
    BOOST_CHECK(selected() == (std::vector<Index>{ 10, 11 }));
    std::vector<Influences> after = weights();
    BOOST_REQUIRE_EQUAL(after.size(), 7U);
    BOOST_CHECK(!after[5].empty() && !after[6].empty());
    after.resize(before.size());
    BOOST_CHECK(after == before);
    BOOST_CHECK(near(uv("wave", 5), { 0.25F, 0.125F }));
    BOOST_CHECK_EQUAL(geometry("torso").vertexCount(), 5U);
    BOOST_CHECK_EQUAL(gloved(), 7U);
}

/**
 * A point added on an outline is a point of it, and one added on a fixed edge divides it.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_is_added_on_an_edge, Bench) {
    BOOST_CHECK_EQUAL(run(mesh::addPointOnEdge(wave(), { 1, 0 }, 0.25F)), "added a point to the mesh wave between points 1 and 0");
    BOOST_CHECK(place("wave", 5) == glm::vec2(0.75F, 0.0F));
    BOOST_CHECK(selected() == std::vector<Index>{ 10 });
    run(mesh::fixEdges(wave(), { { 0, 4 } }));
    run(mesh::addPointOnEdge(wave(), { 0, 4 }, 0.5F));
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 0, 6 }, { 4, 6 } }));
}

/**
 * The image follows the points that move, or stays under them.
 **/
BOOST_FIXTURE_TEST_CASE(points_move_with_the_image_or_over_it, Bench) {
    select({ 9 });
    BOOST_CHECK_EQUAL(run(mesh::movePoints(wave(), { { .point = 4, .to = { 0.75F, 0.5F } } }, false)), "moved 1 point of the mesh wave with its image");
    BOOST_CHECK(place("wave", 4) == glm::vec2(0.75F, 0.5F));
    BOOST_CHECK(uv("wave", 4) == glm::vec2(0.25F, 0.25F));
    BOOST_CHECK(selected() == std::vector<Index>{ 9 });

    const std::vector<Influences> before = weights();
    // the triangle at the right runs evenly from its side to the point that moved
    BOOST_CHECK_EQUAL(run(mesh::movePoints(wave(), { { .point = 1, .to = { 1.25F, 0.25F } }, { .point = 2, .to = { 1.25F, 0.75F } } }, true)),
        "moved 2 points of the mesh wave under its image");
    BOOST_CHECK(near(uv("wave", 1), { 0.75F, 0.125F }));
    BOOST_CHECK(near(uv("wave", 2), { 0.75F, 0.375F }));
    BOOST_CHECK(uv("wave", 4) == glm::vec2(0.25F, 0.25F));
    BOOST_CHECK(weights() == before);
    BOOST_CHECK_EQUAL(run(mesh::movePoints(wave(), { { .point = 4, .to = { -0.5F, 0.5F } }, { .point = 0, .to = { -1.0F, 0.0F } }, { .point = 3, .to = { -1.0F, 1.0F } } }, true)),
        "moved 3 points of the mesh wave under its image");
    BOOST_CHECK_EQUAL(run(mesh::movePoints(wave(), { { .point = 4, .to = { 0.0F, 2.0F } }, { .point = 3, .to = { -1.0F, 3.0F } }, { .point = 2, .to = { 1.0F, 3.0F } } }, false)),
        "moved 3 points of the mesh wave with its image");
    BOOST_CHECK((*mesh::movePoints(wave(), { { .point = 0, .to = place("wave", 0) } }, true))->empty());
}

/**
 * A move that would turn a triangle over cuts the mesh again, and says so.
 **/
BOOST_FIXTURE_TEST_CASE(a_move_says_when_the_mesh_is_cut_again, Bench) {
    run(mesh::addPoints(wave(), { { 0.25F, 0.5F } }));
    BOOST_CHECK_EQUAL(run(mesh::movePoints(wave(), { { .point = 5, .to = { 0.9F, 0.5F } } }, true)),
        "moved 1 point of the mesh wave under its image. Its triangles were cut again");
    BOOST_CHECK(near(uv("wave", 5), { 0.45F, 0.25F }));
}

/**
 * Points go with the fixed edges that end at them, and nothing is selected after it.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_removed_with_their_edges, Bench) {
    run(mesh::fixEdges(wave(), { { 0, 4 }, { 4, 2 } }));
    std::vector<Influences> before = weights();
    select({ 1, 9 });
    BOOST_CHECK_EQUAL(run(mesh::removePoints(wave(), { 4 })), "removed 1 point from the mesh wave with 2 fixed edges");
    BOOST_CHECK(selected().empty());
    before.pop_back();
    BOOST_CHECK(weights() == before);
    BOOST_CHECK(fixed().empty());
    BOOST_CHECK_EQUAL(gloved(), 4U);
    BOOST_CHECK_EQUAL(run(mesh::removePoints(wave(), { 3 })), "removed 1 point from the mesh wave");
}

/**
 * An edge the mesh has is fixed as it stands, and any other is cut into it. Releasing one leaves
 * the triangles.
 **/
BOOST_FIXTURE_TEST_CASE(edges_are_fixed_and_released, Bench) {
    BOOST_CHECK_EQUAL(run(mesh::fixEdges(wave(), { { 4, 0 } })), "gave the mesh wave 1 fixed edge");
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 0, 4 } }));
    BOOST_CHECK((*mesh::fixEdges(wave(), { { 0, 4 } }))->empty());
    run(mesh::movePoints(wave(), { { .point = 4, .to = { 0.75F, 0.25F } } }, true));
    run(mesh::addPoints(wave(), { { 0.25F, 0.75F } }));
    run(mesh::removePoints(wave(), { 4 }));
    BOOST_CHECK_EQUAL(run(mesh::fixEdges(wave(), { { 1, 4 }, { 3, 4 } })).substr(0, 32), "gave the mesh wave 2 fixed edges");
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 1, 4 }, { 3, 4 } }));
    const std::size_t faces = geometry("wave").faceCount();
    BOOST_CHECK_EQUAL(run(mesh::releaseEdges(wave(), { { 4, 1 } })), "released 1 fixed edge of the mesh wave");
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 3, 4 } }));
    BOOST_CHECK_EQUAL(geometry("wave").faceCount(), faces);
    BOOST_CHECK_EQUAL(refused(mesh::releaseEdges(wave(), { { 3, 4 }, { 1, 4 } })), "release edges: no fixed edge joins points 1 and 4");
}

/**
 * An edge drawn from a point ends at a point it adds, inside the mesh or on an edge, in one change.
 * One that another fixed edge is in the way of adds nothing.
 **/
BOOST_FIXTURE_TEST_CASE(an_edge_is_drawn_to_a_new_point, Bench) {
    BOOST_CHECK_EQUAL(run(mesh::drawEdge(wave(), 4, { .inside = { 0.5F, 0.25F } })), "added a point to the mesh wave with a fixed edge from point 4");
    BOOST_CHECK(selected() == std::vector<Index>{ 10 });
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 4, 5 } }));
    run(mesh::drawEdge(wave(), 5, { .edge = Ends{ 0, 1 }, .share = 0.25F }));
    BOOST_CHECK(place("wave", 6) == glm::vec2(0.25F, 0.0F));
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 4, 5 }, { 5, 6 } }));
    BOOST_CHECK(refused(mesh::drawEdge(wave(), 0, { .inside = { 0.75F, 0.2F } })).starts_with("draw edge: "));
    BOOST_CHECK_EQUAL(geometry("wave").vertexCount(), 7U);
    BOOST_CHECK(refused(mesh::drawEdge(wave(), 0, { .inside = { 5.0F, 5.0F } })).ends_with("is outside it"));
}

/**
 * A mesh is named by its slot and its name, and by a skin when another of its slot has the name.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_named_for_a_change, Bench) {
    const figure::Change::Subject found = mesh::subjectOf(scene, this->figure, attachment("wave"));
    BOOST_CHECK_EQUAL(found.slot, "arm");
    BOOST_CHECK_EQUAL(found.region, "wave");
    BOOST_CHECK(found.skin.empty());
    v3d::editor::scene::item::flat::Setup setup = this->figure->setup();
    v3d::editor::scene::item::flat::Attachment other = attachment("wave");
    other.id = scene->nextDocumentId();
    setup.attachments.push_back(other);
    setup.skins.push_back({ .id = other.id + 1, .name = "winter", .attachments = { other.id } });
    scene->nextDocumentId(other.id + 2);
    BOOST_REQUIRE(scene->setup(this->figure->id(), setup).has_value());
    BOOST_CHECK_EQUAL(mesh::subjectOf(scene, this->figure, other).skin, "winter");
    BOOST_CHECK(mesh::subjectOf(scene, this->figure, attachment("wave")).skin.empty());
}

/**
 * What cannot be edited is refused with what to edit instead, or why.
 **/
BOOST_FIXTURE_TEST_CASE(what_is_not_a_mesh_is_refused, Bench) {
    BOOST_CHECK_EQUAL(refused(mesh::addPoints(subject("arm", "glove"), { { 0.5F, 0.25F } })),
        "add points: glove is linked to wave of the slot arm, which is edited instead");
    BOOST_CHECK_EQUAL(refused(mesh::removePoints(subject("arm", "fist"), { 0 })), "remove points: fist is a region, and only a mesh is edited");
    BOOST_CHECK_EQUAL(refused(mesh::addPoints(wave(), {})), "add points: there are no points to add");
    BOOST_CHECK_EQUAL(refused(mesh::movePoints(wave(), {}, false)), "move points: there are no points to move");
    BOOST_CHECK_EQUAL(refused(mesh::removePoints(wave(), {})), "remove points: there are no points to remove");
    BOOST_CHECK_EQUAL(refused(mesh::fixEdges(wave(), {})), "fix edges: there are no edges to fix");
    BOOST_CHECK_EQUAL(refused(mesh::releaseEdges(wave(), {})), "release edges: there are no edges to release");
    BOOST_CHECK_EQUAL(refused(mesh::removePoints(wave(), { 9 })), "remove points: Could not edit the mesh: it has no point 9");
    BOOST_CHECK(refused(mesh::addPoints(wave(), { { 5.0F, 5.0F } })).ends_with("is outside it"));
    BOOST_CHECK(refused(mesh::addPointOnEdge(wave(), { 0, 2 }, 0.5F)).ends_with("no edge joins points 0 and 2"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
