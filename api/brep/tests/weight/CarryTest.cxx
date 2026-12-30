/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Operations.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>

#include <string>
#include <vector>

#include "Weighted.h"

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace weight = v3d::brep::weight;

using v3d::brep::BRep;
using v3d::brep::Index;
using weight::tests::graded;
using weight::tests::holds;
using weight::tests::refusal;
using weight::tests::strip;

/**
 * Whether a mesh is sound and has the groups strip() gives it.
 **/
void whole(const BRep& mesh) {
    BOOST_CHECK_EQUAL(refusal(mesh.validateStrict()), "");
    BOOST_CHECK((mesh.groups() == std::vector<std::string>{ "arm", "hand", "tip" }));
}

BOOST_AUTO_TEST_CASE(weights_split_edge_test) {
    BRep mesh;
    strip(&mesh, graded());
    Index between = 0;
    for (const Index edge : v3d::brep::edgesFrom(mesh, 3)) {
        between = mesh.edge(edge)->vertex() == 5 || mesh.edge(edge)->vertex() == 2 ? edge : between;
    }
    const Index far = mesh.edge(between)->vertex();
    const auto middle = v3d::brep::splitEdge(mesh, between);
    BOOST_REQUIRE(middle.has_value());

    // the new vertex is in every group either end is in, halfway between their weights
    BOOST_CHECK(far == 2 ? holds(mesh, *middle, { { 0, 0.625F }, { 1, 0.375F } }) : holds(mesh, *middle, { { 0, 0.25F }, { 1, 0.25F }, { 2, 0.5F } }));
    BOOST_CHECK(holds(mesh, 3, graded()[3]));
    whole(mesh);
}

BOOST_AUTO_TEST_CASE(weights_split_face_and_extrude_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_REQUIRE(v3d::brep::splitFace(mesh, 0, 0, 2).has_value());
    for (Index point = 0; point < mesh.vertexCount(); point++) {
        BOOST_CHECK(holds(mesh, point, graded()[point]));
    }

    // each copy an extrude makes takes the weights of the vertex it is of
    BOOST_REQUIRE(v3d::brep::extrudeFaces(mesh, { 1 }).has_value());
    BOOST_REQUIRE_EQUAL(mesh.vertexCount(), 10U);
    for (Index copy = 6; copy < mesh.vertexCount(); copy++) {
        Index source = 0;
        while (mesh.vertex(source)->point() != mesh.vertex(copy)->point()) {
            source++;
        }
        BOOST_CHECK(holds(mesh, copy, graded()[source]));
    }
    whole(mesh);
}

BOOST_AUTO_TEST_CASE(weights_inset_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_REQUIRE(v3d::brep::insetFaces(mesh, { 1 }, 0.5F).has_value());

    // the averages of the second face's corners are arm 0.3125, hand 0.3125 and tip 0.375
    for (const Index edge : v3d::brep::faceLoop(mesh, 1)) {
        const Index point = mesh.edge(edge)->vertex();
        const glm::vec3 position = mesh.vertex(point)->point();
        if (position.x > 1.5F && position.y < 0.5F) {
            BOOST_CHECK(holds(mesh, point, { { 0, 0.15625F }, { 1, 0.15625F }, { 2, 0.6875F } }));
        }
        BOOST_CHECK_CLOSE(weight::weightOf(mesh, point, 0) + weight::weightOf(mesh, point, 1) + weight::weightOf(mesh, point, 2), 1.0F, 1.0e-3F);
    }
    BOOST_CHECK(holds(mesh, 5, graded()[5]));
    whole(mesh);
}

BOOST_AUTO_TEST_CASE(weights_merge_test) {
    BRep mesh;
    strip(&mesh, graded());
    const BRep::Snapshot before = mesh.snapshot();
    const auto merged = v3d::brep::mergeVertices(mesh, { 3, 5 });
    BOOST_REQUIRE(merged.has_value());

    // the merged vertex takes the average, and the vertices after a removed one keep their own
    BOOST_CHECK(holds(mesh, *merged, { { 0, 0.25F }, { 1, 0.25F }, { 2, 0.5F } }));
    BOOST_CHECK(holds(mesh, 4, graded()[4]));
    whole(mesh);

    // three equal weights of 1 average to no more than 1
    mesh.restore(before);
    BOOST_REQUIRE(weight::set(mesh, { 0, 1, 2 }, 0, 1.0F, {}).has_value());
    const auto one = v3d::brep::mergeVertices(mesh, { 0, 1, 2 });
    BOOST_REQUIRE(one.has_value());
    BOOST_CHECK_CLOSE(weight::weightOf(mesh, *one, 0), 1.0F, 1.0e-3F);
    whole(mesh);
}

BOOST_AUTO_TEST_CASE(weights_snapshot_test) {
    BRep mesh;
    strip(&mesh, graded());
    const BRep::Snapshot before = mesh.snapshot();
    BOOST_REQUIRE(weight::removeGroup(mesh, 0).has_value());
    BOOST_REQUIRE(weight::set(mesh, { 0 }, 1, 0.5F, {}).has_value());
    mesh.restore(before);
    for (Index point = 0; point < mesh.vertexCount(); point++) {
        BOOST_CHECK(holds(mesh, point, graded()[point]));
    }
    whole(mesh);
}

};  // namespace
